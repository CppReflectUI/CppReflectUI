// What an MP3 file says about itself: its title and artist (an ID3v2.3 or 2.4 tag, else an ID3v1 tag), where
// its sound begins and how long it lasts. The file is input from outside, so nothing is trusted: a tag that is
// cut or lies about its sizes gives less text, never a read past a buffer. It knows no board, so a host
// checks it (tests/mp3_file.cpp) and a fuzzer reads it (fuzz/mp3_file.cpp).

#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string_view>

namespace board {

// The room of one text in UTF-8, with its closing zero.
inline constexpr std::size_t song_text_bytes = 128;
using song_text = std::array<char, song_text_bytes>;

// The bytes of a file, read from anywhere in it.
class file_bytes {
 public:
  // Fills `to` from the byte `at` of the file on, and returns how many it filled: fewer at the end.
  virtual std::size_t read(std::uint64_t at, std::span<std::uint8_t> to) = 0;

 protected:
  ~file_bytes() = default;
};

struct mp3_facts {
  song_text title{};  // empty when no tag says it
  song_text artist{};
  std::uint64_t sound_from = 0;  // the first frame: what a decoder is fed from
  std::uint64_t sound_to   = 0;  // past the last byte of sound
  std::chrono::milliseconds length{};
};

// Why a file is not played.
enum class mp3_fault { no_frame };

// Reads a file of `size` bytes. It fails when no MPEG Layer III frame is found where the sound should begin.
std::expected<mp3_facts, mp3_fault> read_mp3(file_bytes& file, std::uint64_t size);

// The name of a file without ".mp3", as the title of a song with no tag; cut at a whole UTF-8 character.
song_text title_from_name(std::string_view name);

}  // namespace board
