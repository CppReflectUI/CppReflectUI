#pragma once

// Characters of a UTF-8 text and hexadecimal numbers, read by the compiler.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace crui::detail {

// A number in hexadecimal, at least four digits: how a character is written (U+00B0).
consteval std::string hex(std::uint32_t v) {
  std::string out;
  for (int shift = 20; shift >= 0; shift -= 4)
    if (shift < 16 || (v >> shift) != 0) out.push_back("0123456789ABCDEF"[(v >> shift) & 15]);
  return out;
}

// The value of a hex digit, or -1 for another character.
consteval int hex_digit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// The bytes that follow the first one of a UTF-8 character.
consteval std::size_t utf8_tail(unsigned char lead) { return lead < 0x80 ? 0 : lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3; }

// The character of a UTF-8 text that starts at `i`. `i` moves past it.
consteval std::uint32_t next_character(std::string_view text, std::size_t& i) {
  const auto lead = static_cast<unsigned char>(text[i++]);
  const std::size_t tail = utf8_tail(lead);
  std::uint32_t c = tail == 0 ? lead : lead & (0x3fu >> tail);
  for (std::size_t k = 0; k < tail && i < text.size(); ++k) c = c << 6 | (static_cast<unsigned char>(text[i++]) & 0x3f);
  return c;
}

// A character in UTF-8.
consteval std::string utf8_of(std::uint32_t c) {
  constexpr std::uint32_t one_byte = 0x80, two_bytes = 0x800, three_bytes = 0x10000;
  if (c < one_byte) return std::string(1, static_cast<char>(c));
  const int tail = c < two_bytes ? 1 : c < three_bytes ? 2 : 3;
  const std::uint32_t lead = tail == 1 ? 0xc0 : tail == 2 ? 0xe0 : 0xf0;
  std::string out(1, static_cast<char>(lead | c >> (6 * tail)));
  for (int k = tail - 1; k >= 0; --k) out.push_back(static_cast<char>(0x80 | ((c >> (6 * k)) & 0x3f)));
  return out;
}

}  // namespace crui::detail
