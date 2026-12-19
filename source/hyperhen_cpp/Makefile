# HyperHEN v0.9.6 C++20 Subsystems Makefile (PS5 Payload SDK - AMD Zen 2 Optimized)
LLAMA_DIR ?= ../../third_party/llama.cpp

CC  := prospero-clang
CXX := prospero-clang++
AR  := prospero-llvm-ar

CXXFLAGS := -std=c++20 -O3 -march=znver2 -mtune=znver2 -mavx2 -mfma -mf16c \
            -Wall -Wextra -fno-exceptions -fno-rtti \
            -I./include -I./include/third_party \
            -I$(LLAMA_DIR)/include -I$(LLAMA_DIR)/ggml/include \
            -DHYPERHEN_VERSION=\"0.9.6\" -DHYPERHEN_KERNEL_HV_ENABLED=1

LDFLAGS  := -L$(LLAMA_DIR)/build/src -L$(LLAMA_DIR)/build/ggml/src \
            -lllama -lggml -lggml-base -lggml-cpu \
            -lSceAudioOut -lScePad -lSceUserService -lpthread

SRCS := src/hyperhen_bridge.cpp \
        src/hyperhen_subsystems.cpp

OBJS := $(SRCS:.cpp=.o)
TARGET := libhyperhen_cpp.a

all: $(TARGET)

$(TARGET): $(OBJS)
	$(AR) rcs $@ $^
	@echo "[HyperHEN v0.9.6] Built $(TARGET) (AMD Zen 2 + Kernel+HV)"

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
