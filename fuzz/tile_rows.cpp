// Fuzz target for the rows of the watch's PNG reader (ports/esp32s3_amoled_175/watch/main/png_rows.cpp): a map
// tile comes from a tile server, or from a card that anyone may have written.
//
// The rows use the library's pixel writer, so GCC builds this target. ctest replays its corpus under every
// preset, the sanitizers among them (fuzz_corpus_tile_rows), and fuzz/afl.sh fuzzes it with coverage:
//   fuzz/afl.sh 600 tile_rows
//
// The chip inflates a tile with the routine of its ROM, which no host has. So the target stands where that
// routine stands: the data of each IDAT chunk goes to the rows as it is, as inflated bytes, in pieces whose
// size the input's first byte gives. That reaches all of our code that a damaged or hostile file can reach:
// the header, the chunks, the palette, the five filters and the three kinds of pixel.
//
// Beyond "no crash, no sanitizer report" it checks that a form that is read has sides and a pixel of one to
// four bytes, and that the rows write nothing past the picture's pixels.

#include "png_rows.hpp"

#include <crui/color_rule.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace {

void require(bool ok) {
  if (!ok) __builtin_trap();
}

// The side of a map tile: the largest picture the watch gives a buffer for.
constexpr std::size_t tile_side = 256;
constexpr std::size_t pixel_bytes = 2;  // RGB565
constexpr std::size_t most_pixels = tile_side * tile_side * pixel_bytes;
// Bytes after the pixels that the rows must leave as they are.
constexpr std::size_t guard_bytes = 64;
constexpr std::uint8_t guard = 0xA5;
constexpr std::size_t most_bytes_a_pixel = 4;

// Gives the rows the data of a chunk as the chip's inflate routine would give what it made: in pieces.
void give(png_rows::rows& to, png_rows::bytes data, std::size_t piece) {
  while (!data.empty()) {
    const std::size_t part = std::min(piece, data.size());
    to.take(data.first(part));
    data = data.subspan(part);
  }
}

// Whether a form that is read is one the rows can be given: it has sides, and a pixel of one to four bytes.
bool is_sound(const png_rows::form& of) {
  return of.width > 0 && of.height > 0 && of.step() >= 1 && of.step() <= most_bytes_a_pixel;
}

// Gives the rows a palette from memory of the heap and of its exact size: in the file the chunk's check
// follows its data, so a byte read past a palette that is cut off would be no report of a sanitizer.
void give_the_palette(png_rows::rows& to, png_rows::bytes data) {
  const auto alone = std::make_unique<std::uint8_t[]>(data.size());
  std::copy(data.begin(), data.end(), alone.get());
  to.palette({alone.get(), data.size()});
}

// Gives the rows every chunk of the file that they take, in the file's order, up to its end.
void give_the_chunks(png_rows::rows& to, png_rows::bytes file, std::size_t piece) {
  png_rows::bytes rest = png_rows::after_the_signature(file);
  for (png_rows::chunk c = png_rows::next_chunk(rest); c.type != 0 && c.type != png_rows::named("IEND");
       c = png_rows::next_chunk(rest)) {
    if (c.type == png_rows::named("PLTE")) give_the_palette(to, c.data);
    if (c.type == png_rows::named("IDAT")) give(to, c.data, piece);
  }
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size == 0) return 0;
  const std::size_t piece = std::size_t{data[0]} + 1;
  const png_rows::bytes file{data + 1, size - 1};
  const png_rows::form of = png_rows::form_of(file);
  if (!of.readable) return 0;
  require(is_sound(of));
  const std::size_t pixels = static_cast<std::size_t>(of.width) * static_cast<std::size_t>(of.height) * pixel_bytes;
  if (pixels > most_pixels) return 0;  // decode() refuses a picture that its buffer cannot hold

  // Each buffer is of the heap and of its exact size, so a sanitizer sees a byte read or written past it.
  const std::size_t lines = of.line() * 2;
  const auto two_rows = std::make_unique<std::uint8_t[]>(lines);
  const auto out = std::make_unique<std::uint8_t[]>(pixels + guard_bytes);
  std::fill_n(out.get() + pixels, guard_bytes, guard);

  png_rows::rows to{of, {two_rows.get(), lines}, {out.get(), pixels}, &crui::color_kept};
  give_the_chunks(to, file, piece);
  require(std::all_of(out.get() + pixels, out.get() + pixels + guard_bytes, [](std::uint8_t b) { return b == guard; }));
  return 0;
}
