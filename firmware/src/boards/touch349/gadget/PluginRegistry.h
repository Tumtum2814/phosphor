#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace phosphor {
enum class PluginMenu { Tools, Play };

// Shared settings/registration grammar: [a-z][a-z0-9_-]{0,31}, ASCII only.
inline bool validPluginId(const char *key) {
  if (!key || key[0] < 'a' || key[0] > 'z') return false;
  for (std::size_t n = 0; key[n]; ++n) {
    if (n >= 32) return false;
    const char c = key[n];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
  }
  return true;
}

// Allocation-free registry of borrowed, immutable firmware-lifetime AppType descriptors (requires app->key).
// Built-in arrays are trusted: non-null entries/keys, unique IDs, counts <= MaxTiles; they must outlive this object.
// Built-ins always precede enabled plugins and cannot be disabled. Disabled plugins reserve both capacity and
// menu slots. All calls must run on the same task. Registration failure never changes the registry.
template <typename AppType, std::size_t Capacity, std::size_t MaxTiles = 6>
class PluginRegistry {
public:
  PluginRegistry(const AppType *const *tools = nullptr, std::size_t toolsCount = 0,
                 const AppType *const *play = nullptr, std::size_t playCount = 0)
      : builtins_{tools, play}, builtinCounts_{toolsCount, playCount} {}
  enum : std::uint16_t { ApiVersion = 1 };
  std::size_t registeredCount() const { return size_; }
  const AppType *registeredAt(std::size_t index) const {
    return index < size_ ? entries_[index].app : nullptr;
  }
  bool setEnabled(const char *key, bool enabled) {
    if (!key) return false;
    for (std::size_t i = 0; i < size_; ++i) {
      if (!std::strcmp(entries_[i].app->key, key)) {
        entries_[i].enabled = enabled;
        return true;
      }
    }
    return false;
  }
  bool add(const AppType *app, PluginMenu menu, std::uint16_t version, bool enabled) {
    if (size_ >= Capacity || !app || !validPluginId(app->key) || version != ApiVersion || !validMenu(menu)) return false;
    for (int m = 0; m < 2; ++m)
      for (std::size_t i = 0; i < builtinCounts_[m]; ++i)
        if (!std::strcmp(builtins_[m][i]->key, app->key)) return false;
    for (std::size_t i = 0; i < size_; ++i)
      if (!std::strcmp(entries_[i].app->key, app->key)) return false;
    std::size_t reserved = builtinCounts_[static_cast<int>(menu)];
    for (std::size_t i = 0; i < size_; ++i)
      if (entries_[i].menu == menu) ++reserved;
    if (reserved >= MaxTiles) return false;
    entries_[size_++] = {app, menu, enabled};
    return true;
  }
  const AppType *find(const char *key) const {
    if (!key) return nullptr;
    for (int m = 0; m < 2; ++m)
      for (std::size_t i = 0; i < builtinCounts_[m]; ++i)
        if (!std::strcmp(builtins_[m][i]->key, key)) return builtins_[m][i];
    for (std::size_t i = 0; i < size_; ++i)
      if (entries_[i].enabled && !std::strcmp(entries_[i].app->key, key)) return entries_[i].app;
    return nullptr;
  }
  std::size_t count(PluginMenu menu) const {
    if (!validMenu(menu)) return 0;
    std::size_t n = builtinCounts_[static_cast<int>(menu)];
    for (std::size_t i = 0; i < size_; ++i)
      if (entries_[i].menu == menu && entries_[i].enabled) ++n;
    return n;
  }
  const AppType *at(PluginMenu menu, std::size_t index) const {
    if (!validMenu(menu)) return nullptr;
    const int m = static_cast<int>(menu);
    if (index < builtinCounts_[m]) return builtins_[m][index];
    index -= builtinCounts_[m];
    for (std::size_t i = 0; i < size_; ++i)
      if (entries_[i].menu == menu && entries_[i].enabled && index-- == 0) return entries_[i].app;
    return nullptr;
  }
private:
  static bool validMenu(PluginMenu menu) {
    return menu == PluginMenu::Tools || menu == PluginMenu::Play;
  }

  struct Entry { const AppType *app; PluginMenu menu; bool enabled; };
  Entry entries_[Capacity ? Capacity : 1]{};
  std::size_t size_ = 0;
  const AppType *const *builtins_[2];
  std::size_t builtinCounts_[2];
};
} // namespace phosphor
