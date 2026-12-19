/* Copyright (C) 2025 OnionHEN / LightningMods
 * Table-driven SettingPage.OnPressed dispatch contract.
 */
#pragma once

#include <cstddef>
#include <string>

struct MonoObject;

enum class OnPressResult : unsigned char {
  NotMine = 0,
  Handled,
  Consumed,
  EarlyReturn,
};

struct OnPressContext {
  MonoObject *instance = nullptr;
  MonoObject *element = nullptr;
  MonoObject *event = nullptr;
  std::string id;
  std::string value;
  std::string title;
  bool dirty = false;
  bool reload_main = false;
  bool reload_util = false;
};

using OnPressHandler = OnPressResult (*)(OnPressContext &);

struct OnPressExactEntry {
  const char *id;
  OnPressHandler handler;
};

struct OnPressPrefixEntry {
  const char *prefix;
  OnPressHandler handler;
};

const OnPressExactEntry *onpress_overlay_exact(size_t *count);
const OnPressExactEntry *onpress_network_exact(size_t *count);
const OnPressExactEntry *onpress_system_exact(size_t *count);
const OnPressExactEntry *onpress_misc_root_exact(size_t *count);
const OnPressExactEntry *onpress_account_exact(size_t *count);
const OnPressExactEntry *onpress_plugins_exact(size_t *count);

const OnPressPrefixEntry *onpress_payloads_prefix(size_t *count);
const OnPressPrefixEntry *onpress_sprx_prefix(size_t *count);
const OnPressPrefixEntry *onpress_plugins_prefix(size_t *count);
const OnPressPrefixEntry *onpress_cheats_prefix(size_t *count);
const OnPressPrefixEntry *onpress_hyperhen_cpp_prefix(size_t *count);
