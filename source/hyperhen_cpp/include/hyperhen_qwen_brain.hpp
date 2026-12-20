#pragma once
#include "hyperhen_config.hpp"
#include "hyperhen_kernel.hpp"
#include "hyperhen_zen_opt.hpp"
#include "llama.h"

#include <string>
#include <vector>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include <algorithm>
#include <pthread.h>
#include <sys/stat.h>

namespace hyperhen {

enum class AIProfile {
    NONE,
    IDLE_LARGE,
    INGAME_COMPACT
};

class QwenBrain {
public:
    static QwenBrain& Instance() {
        static QwenBrain inst;
        return inst;
    }

    bool Start() {
        if (running_.load() || suspended_for_rest_.load()) return true;
        if (!ConfigManager::Get().qwen_enabled) return true;

        llama_backend_init();
        running_.store(true);
        last_activity_ms_.store(NowMs());
        if (pthread_create(&worker_thread_, nullptr, &QwenBrain::ThreadEntry, this) != 0) {
            running_.store(false);
            llama_backend_free();
            return false;
        }
        return true;
    }

    void Stop() {
        if (!running_.load()) return;
        running_.store(false);
        cv_.notify_all();
        pthread_join(worker_thread_, nullptr);
        UnloadCurrentModel();
        llama_backend_free();
    }

    void EnterStandbyEco() {
        UnloadCurrentModel();
        SetResponse("[Qwen] Standby Eco active - model unloaded to free RAM.");
    }

    void EnterRestMode() {
        suspended_for_rest_.store(true);
        Stop();
    }

    void ResumeFromRestMode() {
        suspended_for_rest_.store(false);
        if (ConfigManager::Get().qwen_enabled) Start();
    }

    void SetGameRunning(bool is_game_active) {
        bool prev = game_active_.exchange(is_game_active);
        if (prev != is_game_active) {
            profile_dirty_.store(true);
            cv_.notify_one();
        }
    }

    void PreferCompactGameModel(bool force_compact) {
        bool prev = force_compact_voice_.exchange(force_compact);
        if (prev != force_compact) {
            profile_dirty_.store(true);
            cv_.notify_one();
        }
    }

    void ForceReloadProfile() {
        profile_dirty_.store(true);
        cv_.notify_one();
    }

    bool IsGameRunning() const { return game_active_.load(); }
    AIProfile ActiveProfile() const { return current_profile_.load(); }
    bool IsBusy() const { return generating_.load(); }

    void SubmitPrompt(const std::string& prompt) {
        if (suspended_for_rest_.load() || prompt.empty()) return;
        if (!ConfigManager::Get().qwen_enabled) {
            SetResponse("[Qwen] AI assistant is currently disabled.");
            return;
        }
        if (!running_.load()) Start();

        last_activity_ms_.store(NowMs());
        {
            std::lock_guard<std::mutex> lock(queue_mtx_);
            if (prompt_queue_.size() >= 4) prompt_queue_.pop();
            prompt_queue_.push(prompt);
        }
        cv_.notify_one();
    }

    std::string GetLastResponse() {
        std::lock_guard<std::mutex> lock(resp_mtx_);
        return last_response_;
    }

private:
    QwenBrain() = default;
    ~QwenBrain() { Stop(); }

    static uint64_t NowMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }

    static void* ThreadEntry(void* arg) {
        static_cast<QwenBrain*>(arg)->WorkerLoop();
        return nullptr;
    }

    static bool FileExistsAndUnderLimit(const std::string& path, uint64_t max_bytes, uint64_t& out_size_mb) {
        struct stat st{};
        if (stat(path.c_str(), &st) != 0) return false;
        uint64_t sz = static_cast<uint64_t>(st.st_size);
        out_size_mb = sz / (1024ULL * 1024ULL);
        return sz > 0 && sz <= max_bytes;
    }

    static std::string PickIdleModelPath(const HyperConfig& cfg, bool is_pro) {
        if (is_pro) {
            std::string pro = ConfigManager::ResolveModelPath(cfg.qwen_model_idle_pro, "qwen2.5-7b-instruct-q6_k.gguf");
            struct stat st{};
            if (stat(pro.c_str(), &st) == 0 && st.st_size > 0) return pro;
            std::string pro_q5 = ConfigManager::ResolveModelPath("", "qwen2.5-7b-instruct-q5_k_m.gguf");
            if (stat(pro_q5.c_str(), &st) == 0 && st.st_size > 0) return pro_q5;
        }
        return ConfigManager::ResolveModelPath(cfg.qwen_model_idle, "qwen2.5-7b-instruct-q4_k_m.gguf");
    }

    static std::string PickIngameModelPath(const HyperConfig& cfg, bool is_pro) {
        struct stat st{};
        if (is_pro) {
            std::string pro3b = ConfigManager::ResolveModelPath(cfg.qwen_model_ingame_pro, "qwen2.5-3b-instruct-q4_k_m.gguf");
            if (stat(pro3b.c_str(), &st) == 0 && st.st_size > 0) return pro3b;
        }
        std::string m15 = ConfigManager::ResolveModelPath(cfg.qwen_model_ingame, "qwen2.5-1.5b-instruct-q4_k_m.gguf");
        if (stat(m15.c_str(), &st) == 0 && st.st_size > 0) return m15;
        // Fallback to v0.9.5 default 0.5B model under /data/Hyper/models/ if present
        return ConfigManager::ResolveModelPath("", "qwen2.5-0.5b-instruct-q4_k_m.gguf");
    }

    void UnloadCurrentModel() {
        if (ctx_ != nullptr) {
            llama_free(ctx_);
            ctx_ = nullptr;
        }
        if (model_ != nullptr) {
            llama_model_free(model_);
            model_ = nullptr;
        }
        current_profile_.store(AIProfile::NONE);
    }

    void EnsureRightModelLoaded() {
        const auto& cfg = ConfigManager::Get();
        auto tel = KernelInterface::GetTelemetry();

        if (!cfg.qwen_enabled || cfg.daemon_mode == 2 ||
            tel.soc_temp_c >= static_cast<float>(cfg.thermal_emergency_c)) {
            UnloadCurrentModel();
            return;
        }

        // Never allow heavy 7B idle models while a game is running or compact voice mode is active
        const bool in_game_or_voice = game_active_.load() || (tel.active_game_pid > 0) || force_compact_voice_.load();
        AIProfile target = (cfg.qwen_auto_switch && !in_game_or_voice)
                           ? AIProfile::IDLE_LARGE
                           : AIProfile::INGAME_COMPACT;

        Zen2Optimizer::OptimizeCurrentThread(
            target == AIProfile::INGAME_COMPACT ? ZenThreadRole::QWEN_INGAME : ZenThreadRole::QWEN_IDLE_BURST
        );

        const int effective_max_gb = tel.is_ps5_pro ? std::max(cfg.max_idle_model_gb, 7) : cfg.max_idle_model_gb;
        const uint64_t max_bytes = Zen2Optimizer::GetMaxIdleModelBytes(effective_max_gb);
        const std::string idle_path = PickIdleModelPath(cfg, tel.is_ps5_pro);
        const std::string ingame_path = PickIngameModelPath(cfg, tel.is_ps5_pro);

        uint64_t idle_size_mb = 0;
        if (target == AIProfile::IDLE_LARGE) {
            if (!FileExistsAndUnderLimit(idle_path, max_bytes, idle_size_mb) ||
                (tel.free_ram_mb < idle_size_mb + static_cast<uint64_t>(cfg.min_free_ram_mb))) {
                target = AIProfile::INGAME_COMPACT;
            }
        }

        if (model_ != nullptr && ctx_ != nullptr &&
            current_profile_.load() == target && !profile_dirty_.load()) {
            return;
        }

        profile_dirty_.store(false);
        UnloadCurrentModel();

        const std::string target_path = (target == AIProfile::IDLE_LARGE) ? idle_path : ingame_path;

        uint64_t model_mb = 0;
        if (!FileExistsAndUnderLimit(target_path, max_bytes, model_mb)) {
            SetResponse("[Qwen] No GGUF model found in /data/HyperHEN/models/ or /data/Hyper/models/.");
            return;
        }

        if (tel.free_ram_mb < model_mb + static_cast<uint64_t>(cfg.min_free_ram_mb)) {
            SetResponse("[Qwen] Insufficient free RAM to load model safely.");
            return;
        }

        llama_model_params mparams = llama_model_default_params();
        mparams.n_gpu_layers = 0;
        mparams.use_mmap     = true;

        model_ = llama_model_load_from_file(target_path.c_str(), mparams);
        if (!model_) {
            SetResponse("[Qwen] Failed to load model: " + target_path);
            return;
        }

        const bool is_ingame = (target == AIProfile::INGAME_COMPACT);
        int threads = Zen2Optimizer::GetRecommendedThreads(is_ingame);
        if (tel.soc_temp_c >= static_cast<float>(cfg.thermal_throttle_c)) {
            threads = std::min(threads, 2);
        }
        const int ctx_size = Zen2Optimizer::GetRecommendedContextSize(
            is_ingame ? cfg.qwen_ctx_ingame : cfg.qwen_ctx_idle, is_ingame
        );

        llama_context_params cparams = llama_context_default_params();
        cparams.n_ctx           = static_cast<uint32_t>(ctx_size);
        cparams.n_batch         = 256;
        cparams.n_threads       = threads;
        cparams.n_threads_batch = threads;

        ctx_ = llama_init_from_model(model_, cparams);
        if (!ctx_) {
            llama_model_free(model_);
            model_ = nullptr;
            SetResponse("[Qwen] Failed to allocate llama_context.");
            return;
        }

        current_profile_.store(target);
        last_activity_ms_.store(NowMs());
    }

    std::string RunLlamaInference(const std::string& user_prompt) {
        if (!model_ || !ctx_) return "[Qwen] Model not loaded.";

        const llama_vocab* vocab = llama_model_get_vocab(model_);
        std::string formatted =
            "<|im_start|>system\nYou are the HyperHEN v0.9.7 PS5 assistant. Be concise and helpful.<|im_end|>\n"
            "<|im_start|>user\n" + user_prompt + "<|im_end|>\n"
            "<|im_start|>assistant\n";

        std::vector<llama_token> tokens(1024);
        int n_tokens = llama_tokenize(
            vocab, formatted.c_str(), static_cast<int32_t>(formatted.size()),
            tokens.data(), static_cast<int32_t>(tokens.size()), true, true
        );
        if (n_tokens < 0) return "[Qwen] Prompt tokenization failed.";
        tokens.resize(n_tokens);

        llama_memory_clear(llama_get_memory(ctx_), true);

        llama_batch batch = llama_batch_get_one(tokens.data(), static_cast<int32_t>(tokens.size()));
        if (llama_decode(ctx_, batch) != 0) return "[Qwen] llama_decode error on prompt.";

        llama_sampler* smpl = llama_sampler_chain_init(llama_sampler_chain_default_params());
        llama_sampler_chain_add(smpl, llama_sampler_init_greedy());

        std::string output;
        for (int i = 0; i < 256; ++i) {
            if (!running_.load() || profile_dirty_.load() || suspended_for_rest_.load()) {
                output += " [Aborted]";
                break;
            }
            llama_token new_token = llama_sampler_sample(smpl, ctx_, -1);
            if (llama_vocab_is_eog(vocab, new_token)) break;

            char piece[128];
            int n_chars = llama_token_to_piece(vocab, new_token, piece, sizeof(piece), 0, true);
            if (n_chars > 0) output.append(piece, n_chars);

            SetResponse(output);
            batch = llama_batch_get_one(&new_token, 1);
            if (llama_decode(ctx_, batch) != 0) break;
        }

        llama_sampler_free(smpl);
        return output.empty() ? "[No output]" : output;
    }

    void SetResponse(const std::string& text) {
        std::lock_guard<std::mutex> lock(resp_mtx_);
        last_response_ = text;
    }

    void WorkerLoop() {
        Zen2Optimizer::OptimizeCurrentThread(ZenThreadRole::QWEN_IDLE_BURST);
        while (running_.load()) {
            std::string prompt;
            {
                std::unique_lock<std::mutex> lock(queue_mtx_);
                cv_.wait_for(lock, std::chrono::seconds(1), [this] {
                    return !running_.load() || !prompt_queue_.empty() || profile_dirty_.load();
                });

                if (!running_.load()) break;
                if (!prompt_queue_.empty()) {
                    prompt = std::move(prompt_queue_.front());
                    prompt_queue_.pop();
                }
            }

            const auto& cfg = ConfigManager::Get();
            if (prompt.empty() && !profile_dirty_.load() && model_ != nullptr && cfg.qwen_idle_unload_sec > 0) {
                uint64_t idle_ms = NowMs() - last_activity_ms_.load();
                if (idle_ms >= static_cast<uint64_t>(cfg.qwen_idle_unload_sec) * 1000ULL) {
                    UnloadCurrentModel();
                }
                continue;
            }

            if (cfg.daemon_mode == 1 && prompt.empty()) continue;

            EnsureRightModelLoaded();

            if (!prompt.empty() && model_ != nullptr && ctx_ != nullptr) {
                generating_.store(true);
                last_activity_ms_.store(NowMs());

                std::string reply = RunLlamaInference(prompt);
                SetResponse(reply);

                generating_.store(false);
                last_activity_ms_.store(NowMs());

                if (cfg.daemon_mode == 1) {
                    UnloadCurrentModel();
                }
            }
        }
    }

    pthread_t worker_thread_{};
    std::atomic<bool> running_{false};
    std::atomic<bool> suspended_for_rest_{false};
    std::atomic<bool> game_active_{false};
    std::atomic<bool> force_compact_voice_{false};
    std::atomic<bool> profile_dirty_{true};
    std::atomic<bool> generating_{false};
    std::atomic<AIProfile> current_profile_{AIProfile::NONE};
    std::atomic<uint64_t> last_activity_ms_{0};

    llama_model*   model_ = nullptr;
    llama_context* ctx_   = nullptr;

    std::mutex queue_mtx_;
    std::condition_variable cv_;
    std::queue<std::string> prompt_queue_;

    std::mutex resp_mtx_;
    std::string last_response_ = "Qwen v0.9.7 ready (Dual-Path + PS5 Pro Optimized).";
};

} // namespace hyperhen
