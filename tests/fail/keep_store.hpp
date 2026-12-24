#pragma once

#include <cstdint>
#include <optional>

// The least that crui::keeper takes as a store.
struct no_store {
  std::optional<std::int32_t> read(const char*) { return std::nullopt; }
  bool write(const char*, std::int32_t) { return true; }
};
inline no_store store;
