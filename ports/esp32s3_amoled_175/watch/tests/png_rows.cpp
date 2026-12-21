// A desk check of the PNG reader's rows, with three invented pictures of the same pixels (a palette, RGB and
// RGBA; tests/make_tiles.py writes them). The inflated bytes come in pieces of several sizes, as they do
// from the chip's inflate routine.
#include "png_rows.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

namespace {

constexpr unsigned char palette_png[] = {
#embed "tiles/palette.png"
};
constexpr unsigned char palette_inflated[] = {
#embed "tiles/palette.inflated"
};
constexpr unsigned char rgb_png[] = {
#embed "tiles/rgb.png"
};
constexpr unsigned char rgb_inflated[] = {
#embed "tiles/rgb.inflated"
};
constexpr unsigned char rgba_png[] = {
#embed "tiles/rgba.png"
};
constexpr unsigned char rgba_inflated[] = {
#embed "tiles/rgba.inflated"
};

constexpr int side              = 24;          // of the pictures
constexpr std::uint32_t pixels_sum = 1965451186;  // what make_tiles.py printed for all three
constexpr std::size_t pieces[]{1, 7, 25, 4096};

std::uint32_t sum_of(std::span<const std::uint8_t> bytes) {
  std::uint32_t s = 2166136261u;
  for (const std::uint8_t b : bytes) s = (s ^ b) * 16777619u;
  return s;
}

// Gives the rows the file's palette, and says how many chunks of data the file has.
int read_the_chunks(png_rows::bytes file, png_rows::rows& to) {
  png_rows::bytes rest = png_rows::after_the_signature(file);
  int data_chunks = 0;
  for (auto c = png_rows::next_chunk(rest); c.type != 0; c = png_rows::next_chunk(rest)) {
    if (c.type == png_rows::named("PLTE")) to.palette(c.data);
    if (c.type == png_rows::named("IDAT")) ++data_chunks;
  }
  return data_chunks;
}

// Feeds the rows `piece` inflated bytes at a time.
bool reads(png_rows::bytes file, png_rows::bytes inflated, std::size_t piece) {
  const png_rows::form of = png_rows::form_of(file);
  if (!of.readable || of.width != side || of.height != side) return false;
  std::vector<std::uint8_t> lines(of.line() * 2), out(static_cast<std::size_t>(side) * side * 2);
  png_rows::rows to{of, lines, out};
  if (read_the_chunks(file, to) != 2 || to.whole()) return false;
  for (; inflated.size() > piece; inflated = inflated.subspan(piece)) to.take(inflated.first(piece));
  to.take(inflated);
  return to.whole() && sum_of(out) == pixels_sum;
}

bool reads_in_every_piece(png_rows::bytes file, png_rows::bytes inflated) {
  for (const std::size_t piece : pieces)
    if (!reads(file, inflated, piece)) return false;
  return true;
}

// A file that is no PNG, one cut off in its header, and one of a kind not read (sixteen bits a channel).
bool refuses_what_it_cannot_read() {
  const png_rows::bytes file{palette_png};
  if (png_rows::form_of(file.first(20)).readable) return false;
  std::vector<std::uint8_t> other(file.begin(), file.end());
  other[0] = 'x';
  if (png_rows::form_of(other).readable) return false;
  other.assign(file.begin(), file.end());
  constexpr std::size_t depth_at = 24;  // the signature, a chunk's length and name, the width and the height
  other[depth_at] = 16;
  return !png_rows::form_of(other).readable;
}

}  // namespace

int main() {
  if (!reads_in_every_piece(palette_png, palette_inflated)) return 1;
  if (!reads_in_every_piece(rgb_png, rgb_inflated)) return 2;
  if (!reads_in_every_piece(rgba_png, rgba_inflated)) return 3;
  if (!refuses_what_it_cannot_read()) return 4;
  std::puts("ok");
  return 0;
}
