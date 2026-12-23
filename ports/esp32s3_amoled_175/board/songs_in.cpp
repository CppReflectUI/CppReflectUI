// A song from the console to the card, a part at a time: the console's driver drops what does not fit its
// buffer, so the sender waits for a line before each part.

#include "songs_in.hpp"

#include "card.hpp"
#include "driver/usb_serial_jtag.h"
#include "esp_rom_crc.h"
#include "freertos/FreeRTOS.h"
#include "told_song.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <new>
#include <span>
#include <sys/stat.h>
#include <unistd.h>

namespace board {
namespace {

constexpr const char* folder    = "/card/music";
constexpr const char* part_file = "/card/music/part.tmp";
constexpr mode_t folder_mode    = 0775;
// Half of the console's buffer (console_bytes in amoled_175.cpp). tools/board_music.py sends as much.
constexpr std::size_t part_bytes = 2048;
constexpr TickType_t part_within = pdMS_TO_TICKS(3000);

using path = std::array<char, sizeof "/card/music/" + song_line::longest_name>;

struct closed {
  void operator()(std::FILE* file) const { std::fclose(file); }
};

path path_of(std::string_view name) {
  path at{};
  std::snprintf(at.data(), at.size(), "%s/%.*s", folder, static_cast<int>(name.size()), name.data());
  return at;
}

bool is_there(const char* at) {
  struct stat found{};
  return ::stat(at, &found) == 0;
}

bool filled(std::span<std::uint8_t> part) {
  while (!part.empty()) {
    const int came = usb_serial_jtag_read_bytes(part.data(), part.size(), part_within);
    if (came <= 0) return false;
    part = part.subspan(static_cast<std::size_t>(came));
  }
  return true;
}

// Why the song is not whole in the part file, or nullptr when it is.
const char* received(const told_song& song) {
  const std::unique_ptr<std::FILE, closed> file{std::fopen(part_file, "wb")};
  const std::unique_ptr<std::uint8_t[]> room{new (std::nothrow) std::uint8_t[part_bytes]};
  if (file == nullptr || room == nullptr) return "no file or no memory";
  std::uint32_t crc = 0;
  for (std::uint32_t at = 0; at < song.bytes;) {
    std::printf("\nSONG-SEND %lu\n", static_cast<unsigned long>(at));
    std::fflush(stdout);
    const std::span<std::uint8_t> part{room.get(), std::min<std::size_t>(part_bytes, song.bytes - at)};
    if (!filled(part)) return "the bytes stopped";
    if (std::fwrite(part.data(), 1, part.size(), file.get()) != part.size()) return "the card took no more";
    crc = esp_rom_crc32_le(crc, part.data(), part.size());
    at += static_cast<std::uint32_t>(part.size());
  }
  if (std::fflush(file.get()) != 0) return "the card took no more";
  return crc == song.crc ? nullptr : "the bytes are not the ones announced";
}

// Why the song is not kept on the card, or nullptr when it is.
const char* kept(const told_song& song) {
  const auto room = start_card();
  if (!room) return "no card";
  if (room->free < song.bytes) return "the card is full";
  ::mkdir(folder, folder_mode);  // it fails when the folder is there, and the file says so when it is not
  const path at = path_of(song.name);
  if (is_there(at.data())) return "it is on the card already";
  const char* why = received(song);
  if (why == nullptr && std::rename(part_file, at.data()) != 0) why = "the card did not name it";
  if (why != nullptr) ::unlink(part_file);
  return why;
}

}  // namespace

bool take_a_song(std::string_view line) {
  if (!announces_a_song(line)) return false;
  const auto song = read_told_song(line);
  const char* why = song ? kept(*song) : "the line is not in its form";
  if (why != nullptr) std::printf("\nSONG-REFUSED %s\n", why);
  else std::printf("\nSONG-KEPT %lu\n", static_cast<unsigned long>(song->bytes));
  std::fflush(stdout);
  return true;
}

}  // namespace board
