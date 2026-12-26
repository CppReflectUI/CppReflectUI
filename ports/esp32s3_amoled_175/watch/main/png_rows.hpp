#pragma once

// A PNG file read row by row into the display's sixteen-bit pixels. This part knows no chip: it reads the
// file's chunks and turns inflated bytes into rows. decode() inflates with the routine of the chip's ROM, so
// the working memory is a window of 32 KB, the routine's state and two rows, whatever the picture's size.
// The colours go through a rule (crui::color_rule) on the way, so one file gives the light and the dark map.

#include <crui/color_rule.hpp>
#include <crui/pixels.hpp>

#include <cstddef>
#include <cstdint>
#include <span>

namespace png_rows {

using bytes = std::span<const std::uint8_t>;

// What the file's header states. `readable` is false for a file that is no PNG of a kind read here: eight
// bits a channel, with a palette, RGB or RGBA, not interlaced.
struct form {
  int width = 0;
  int height = 0;
  int kind = 0;
  bool readable = false;

  // The bytes of a pixel in the file, and of a row with its filter byte.
  std::size_t step() const;
  std::size_t line() const { return static_cast<std::size_t>(width) * step() + 1; }
};
form form_of(bytes file);

// A part of the file with a name of four letters, as one number.
struct chunk {
  std::uint32_t type = 0;
  bytes data;
};
constexpr std::uint32_t named(const char (&n)[5]) {
  return static_cast<std::uint32_t>(n[0]) << 24 | static_cast<std::uint32_t>(n[1]) << 16 |
         static_cast<std::uint32_t>(n[2]) << 8 | static_cast<std::uint32_t>(n[3]);
}

// The chunks after the header, one at each call; a chunk of type 0 when the file ends or is cut off.
bytes after_the_signature(bytes file);
chunk next_chunk(bytes& rest);

// The rows of a picture while it is decoded: inflated bytes come in, in pieces of any size, and each row
// that is whole has its filter taken off and is written as RGB565, the low byte first, with no padding.
class rows {
 public:
  // `lines` holds two rows of form.line() bytes, all zeros; `out` holds width * height * 2 bytes.
  rows(const form& of, std::span<std::uint8_t> lines, std::span<std::uint8_t> out, crui::color_rule rule);

  void palette(bytes colours);  // the data of the chunk PLTE
  void take(bytes inflated);
  bool whole() const { return done_ == form_.height; }

 private:
  void emit();

  form form_;
  std::size_t step_, line_;
  std::uint8_t* now_;
  std::uint8_t* above_;
  std::size_t filled_ = 0;
  int done_ = 0;
  std::uint8_t* out_;
  crui::pixel_writer writer_;
};

// Decodes `file` into `pixels` (width * height * 2 bytes). False when the file is damaged, of another
// kind, `pixels` is too small, another decode runs or there is no memory for its rows. Defined for the chip
// only.
bool decode(bytes file, std::span<std::uint8_t> pixels, crui::color_rule rule);

}  // namespace png_rows
