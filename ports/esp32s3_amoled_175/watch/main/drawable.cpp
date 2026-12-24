#include "drawable.hpp"

#include "letters.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace {

constexpr std::string_view beyond_ascii = watch::letters_beyond_ascii;
constexpr std::pair<std::string_view, std::string_view> plain[] = {
  {"\u2018", "'"}, {"\u2019", "'"}, {"\u201a", "'"}, {"\u201c", "\""}, {"\u201d", "\""}, {"\u201e", "\""},
  {"\u2013", "-"}, {"\u2014", "-"}, {"\u2026", "..."}, {"\u00a0", " "}, {"\n", " "},
};

// What stands for the character `one`; nothing for one the fonts do not draw.
std::string_view drawn_as(std::string_view one) {
  const auto lead = static_cast<unsigned char>(one.front());
  for (const auto& [wide, narrow] : plain)
    if (one == wide) return narrow;
  if (lead >= 0x20 && lead < 0x7f) return one;
  return one.size() == 2 && beyond_ascii.find(one) != std::string_view::npos ? one : std::string_view{};
}

}  // namespace

void drawable(std::string_view from, std::span<char> to) {
  std::size_t out = 0;
  for (std::size_t at = 0; at < from.size();) {
    const auto lead          = static_cast<unsigned char>(from[at]);
    const std::size_t length = lead < 0x80 ? 1 : lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;
    const std::string_view one = from.substr(at, length);
    at += length;
    if (one.size() != length) break;
    const std::string_view keep = drawn_as(one);
    if (out + keep.size() >= to.size()) break;
    std::ranges::copy(keep, to.begin() + static_cast<std::ptrdiff_t>(out));
    out += keep.size();
  }
  to[out] = 0;
}
