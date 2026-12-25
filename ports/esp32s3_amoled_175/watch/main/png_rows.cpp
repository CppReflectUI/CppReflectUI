#include "png_rows.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>

namespace png_rows {
namespace {

constexpr std::size_t signature_bytes = 8;
constexpr std::size_t chunk_head      = 8;   // a length and a type
constexpr std::size_t chunk_check     = 4;   // the CRC after the data
constexpr std::size_t header_bytes    = 13;  // of IHDR
constexpr int palette_kind = 3, rgb_kind = 2, rgba_kind = 6;
constexpr int eight_bits = 8;
// The longest side of a picture that is read. A file states its own size, and the bytes of its pixels are
// counted in 32 bits on the chip: two sides of this length, four bytes a pixel, stay far below that.
constexpr int longest_side = 4096;

std::uint32_t big32(const std::uint8_t* p) {
  return static_cast<std::uint32_t>(p[0]) << 24 | static_cast<std::uint32_t>(p[1]) << 16 |
         static_cast<std::uint32_t>(p[2]) << 8 | p[3];
}

std::uint16_t packed(std::uint8_t red, std::uint8_t green, std::uint8_t blue) {
  return static_cast<std::uint16_t>((red >> 3) << 11 | (green >> 2) << 5 | blue >> 3);
}

std::uint8_t paeth(int a, int b, int c) {
  const int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
  return static_cast<std::uint8_t>(pa <= pb && pa <= pc ? a : pb <= pc ? b : c);
}

// The four filters of PNG, taken off `row` (its bytes after the filter byte) with the row above in `above`.
void off_left(std::uint8_t* row, std::size_t n, std::size_t step) {
  for (std::size_t i = step; i < n; ++i) row[i] = static_cast<std::uint8_t>(row[i] + row[i - step]);
}
void off_above(std::uint8_t* row, const std::uint8_t* above, std::size_t n) {
  for (std::size_t i = 0; i < n; ++i) row[i] = static_cast<std::uint8_t>(row[i] + above[i]);
}
void off_average(std::uint8_t* row, const std::uint8_t* above, std::size_t n, std::size_t step) {
  for (std::size_t i = 0; i < n; ++i)
    row[i] = static_cast<std::uint8_t>(row[i] + ((i < step ? 0 : row[i - step]) + above[i]) / 2);
}
void off_paeth(std::uint8_t* row, const std::uint8_t* above, std::size_t n, std::size_t step) {
  for (std::size_t i = 0; i < n; ++i)
    row[i] = static_cast<std::uint8_t>(
      row[i] + paeth(i < step ? 0 : row[i - step], above[i], i < step ? 0 : above[i - step]));
}

void unfilter(int filter, std::uint8_t* row, const std::uint8_t* above, std::size_t n, std::size_t step) {
  if (filter == 1) off_left(row, n, step);
  if (filter == 2) off_above(row, above, n);
  if (filter == 3) off_average(row, above, n, step);
  if (filter == 4) off_paeth(row, above, n, step);
}

bool known(int kind) { return kind == palette_kind || kind == rgb_kind || kind == rgba_kind; }

bool is_a_side(int pixels) { return pixels > 0 && pixels <= longest_side; }

}  // namespace

std::size_t form::step() const { return kind == palette_kind ? 1 : kind == rgb_kind ? 3 : 4; }

bytes after_the_signature(bytes file) {
  static constexpr std::array<std::uint8_t, signature_bytes> signature{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
  if (file.size() < signature_bytes || !std::equal(signature.begin(), signature.end(), file.begin())) return {};
  return file.subspan(signature_bytes);
}

chunk next_chunk(bytes& rest) {
  if (rest.size() < chunk_head + chunk_check) return {};
  const std::size_t length = big32(rest.data());
  if (length > rest.size() - chunk_head - chunk_check) return {};
  const chunk found{big32(rest.data() + 4), rest.subspan(chunk_head, length)};
  rest = rest.subspan(chunk_head + length + chunk_check);
  return found;
}

form form_of(bytes file) {
  bytes rest = after_the_signature(file);
  const chunk first = next_chunk(rest);
  if (first.type != named("IHDR") || first.data.size() != header_bytes) return {};
  const std::uint8_t* d = first.data.data();
  const form stated{.width = static_cast<int>(big32(d)), .height = static_cast<int>(big32(d + 4)), .kind = d[9]};
  const bool plain = d[8] == eight_bits && d[12] == 0 && is_a_side(stated.width) && is_a_side(stated.height);
  return {.width = stated.width, .height = stated.height, .kind = stated.kind, .readable = plain && known(stated.kind)};
}

rows::rows(const form& of, std::span<std::uint8_t> lines, std::span<std::uint8_t> out)
    : form_(of), step_(of.step()), line_(of.line()), now_(lines.data()), above_(lines.data() + of.line()),
      out_(out.data()) {}

void rows::palette(bytes colours) {
  for (std::size_t i = 0; i < std::min(colours.size() / 3, most_colours); ++i)
    colours_[i] = packed(colours[i * 3], colours[i * 3 + 1], colours[i * 3 + 2]);
}

void rows::emit() {
  unfilter(now_[0], now_ + 1, above_ + 1, line_ - 1, step_);
  std::uint8_t* to = out_ + static_cast<std::size_t>(done_) * static_cast<std::size_t>(form_.width) * 2;
  const std::uint8_t* from = now_ + 1;
  for (int x = 0; x < form_.width; ++x, from += step_, to += 2) {
    const std::uint16_t p = step_ == 1 ? colours_[from[0]] : packed(from[0], from[1], from[2]);
    to[0] = static_cast<std::uint8_t>(p & 0xff), to[1] = static_cast<std::uint8_t>(p >> 8);
  }
  std::swap(now_, above_);
  filled_ = 0, ++done_;
}

void rows::take(bytes inflated) {
  while (!inflated.empty() && !whole()) {
    const std::size_t part = std::min(inflated.size(), line_ - filled_);
    std::memcpy(now_ + filled_, inflated.data(), part);
    filled_ += part, inflated = inflated.subspan(part);
    if (filled_ == line_) emit();
  }
}

}  // namespace png_rows
