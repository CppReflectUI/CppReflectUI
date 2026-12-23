// The console's line that announces a song for the card: "f <bytes> <crc32, eight hex digits> <name>.mp3".
// Nothing here knows the board: the compiler runs the checks below.

#pragma once

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>

namespace board {

// A song that comes over the console. The name is a part of the line it was read from.
struct told_song {
  std::uint32_t bytes;
  std::uint32_t crc;
  std::string_view name;
};

namespace song_line {

inline constexpr std::string_view begins  = "f ";
inline constexpr std::string_view ends    = ".mp3";
inline constexpr std::size_t longest_name = 64;
inline constexpr std::size_t crc_digits   = 8;
inline constexpr std::uint32_t most_bytes = 32 * 1024 * 1024;  // half an hour at 128 kbit/s
inline constexpr int decimal = 10, hexadecimal = 16;

constexpr bool is_plain(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
}

// A name of letters, digits, '-' and '_' before ".mp3": it names no other folder and no hidden file.
constexpr bool is_a_song_name(std::string_view name) {
  if (name.size() <= ends.size() || name.size() > longest_name || !name.ends_with(ends)) return false;
  return std::ranges::all_of(name.substr(0, name.size() - ends.size()), is_plain);
}

// Takes the word before the next space off the line, as a number.
constexpr std::optional<std::uint32_t> take_number(std::string_view& line, int base) {
  const std::size_t space = line.find(' ');
  if (space == std::string_view::npos) return std::nullopt;
  std::uint32_t number    = 0;
  const char* const end   = line.data() + space;
  const auto [read, wrong] = std::from_chars(line.data(), end, number, base);
  if (wrong != std::errc{} || read != end) return std::nullopt;
  line.remove_prefix(space + 1);
  return number;
}

}  // namespace song_line

constexpr bool announces_a_song(std::string_view line) { return line.starts_with(song_line::begins); }

// The song a line announces, or nothing when a number or the name is not as the line's form says.
constexpr std::optional<told_song> read_told_song(std::string_view line) {
  if (!announces_a_song(line)) return std::nullopt;
  line.remove_prefix(song_line::begins.size());
  const auto bytes = song_line::take_number(line, song_line::decimal);
  if (!bytes || *bytes == 0 || *bytes > song_line::most_bytes) return std::nullopt;
  if (line.find(' ') != song_line::crc_digits) return std::nullopt;
  const auto crc = song_line::take_number(line, song_line::hexadecimal);
  if (!crc || !song_line::is_a_song_name(line)) return std::nullopt;
  return told_song{.bytes = *bytes, .crc = *crc, .name = line};
}

static_assert(read_told_song("f 12 0000ff01 a-song_1.mp3")->crc == 0xFF01);
static_assert(read_told_song("f 12 0000ff01 a-song_1.mp3")->name == "a-song_1.mp3");
static_assert(!read_told_song("f 12 0000ff01 ../a.mp3"), "a name leaves the folder");
static_assert(!read_told_song("f 12 0000ff01 .mp3"));
static_assert(!read_told_song("f 12 0000ff01 a.txt"));
static_assert(!read_told_song("f 12 ff01 a.mp3"));
static_assert(!read_told_song("f 0 0000ff01 a.mp3"));
static_assert(!read_told_song("f -1 0000ff01 a.mp3"));
static_assert(!read_told_song("f 99999999999 0000ff01 a.mp3"));
static_assert(!read_told_song("f 12"));

}  // namespace board
