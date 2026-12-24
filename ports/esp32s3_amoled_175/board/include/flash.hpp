// A part of the chip's flash that keeps numbers between starts: a store for a crui::keeper.

#pragma once

#include <cstdint>
#include <optional>

namespace board {

// The numbers under one name of at most 15 characters, apart from what other parts of the board keep. A write
// holds up the chip for some milliseconds, so it is for what changes rarely.
class flash {
  const char* space_;

 public:
  explicit flash(const char* space);

  std::optional<std::int32_t> read(const char* key) const;
  bool write(const char* key, std::int32_t number) const;
};

}  // namespace board
