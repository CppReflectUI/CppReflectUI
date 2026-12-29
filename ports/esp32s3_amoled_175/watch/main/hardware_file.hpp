// The file a hardware check writes to the card and reads back: what stands in it, and whether what came
// back is that.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace hardware {

// Under its own name, beside nothing of the watch: not in the folder of the songs or of the tiles.
inline constexpr const char* check_file = "/card/crui_check.tmp";

// One cluster of most cards, so the write goes through the file system and not only its cache of a sector.
inline constexpr std::size_t check_bytes = 4096;

// A byte that depends on its place, so that a block read from the wrong place is seen.
constexpr std::uint8_t byte_at(std::size_t place) {
  constexpr std::size_t prime = 251;
  return static_cast<std::uint8_t>((place % prime) ^ (place >> 8));
}

constexpr void fill(std::span<std::uint8_t> block) {
  for (std::size_t i = 0; i < block.size(); ++i) block[i] = byte_at(i);
}

// Whether `block` is the whole file as it was written.
constexpr bool came_back(std::span<const std::uint8_t> block) {
  if (block.size() != check_bytes) return false;
  for (std::size_t i = 0; i < block.size(); ++i)
    if (block[i] != byte_at(i)) return false;
  return true;
}

}  // namespace hardware
