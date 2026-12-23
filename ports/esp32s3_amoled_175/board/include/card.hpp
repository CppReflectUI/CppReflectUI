// The card slot of the board: a microSD card with a FAT file system, for what the watch keeps between starts.

#pragma once

#include <cstdint>
#include <optional>

namespace board {

// Where the card's files are once start_card() gave its room. The project reads long file names, in UTF-8
// (CONFIG_FATFS_API_ENCODING_UTF_8 in watch/sdkconfig.defaults).
inline constexpr const char* card_path = "/card";

// The room on a card, in bytes.
struct card_room {
  std::uint64_t all;
  std::uint64_t free;
};

// Mounts the card and says on the console what it found. Nothing when the slot is empty or the card has no
// file system the board reads, which is FAT16 or FAT32 in a master boot record: the console then says what
// the card holds and how to format it, and the card is left as it is. The board never formats a card.
std::optional<card_room> start_card();

// Writes a file to the card, reads it back, compares it and deletes it, and says the times on the console.
// False when a step fails or no card is mounted. It is a check of a card, not a part of a program's start.
bool try_card();

}  // namespace board
