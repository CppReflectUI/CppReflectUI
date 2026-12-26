// png_rows::decode for the chip: the inflate routine of the ROM, with its window in the external RAM.

#include "png_rows.hpp"

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "miniz.h"

#include <atomic>
#include <cstring>

namespace png_rows {
namespace {

constexpr std::size_t window = TINFL_LZ_DICT_SIZE;

struct working {
  tinfl_decompressor* state;
  std::uint8_t* dictionary;
  std::uint8_t* lines;
};

// The routine's state and window, in the external RAM: for one decoder at a time, so a decode that runs beside
// another one fails.
EXT_RAM_BSS_ATTR tinfl_decompressor state_room;
EXT_RAM_BSS_ATTR std::uint8_t window_room[window];
constinit std::atomic_flag rooms_taken{};

// The rooms, cleared, for as long as this lives; `has_them` is false while another decoder has them.
class rooms {
 public:
  rooms() : has_them_(!rooms_taken.test_and_set()) {
    if (!has_them_) return;
    std::memset(&state_room, 0, sizeof state_room);
    std::memset(window_room, 0, sizeof window_room);
  }
  ~rooms() {
    if (has_them_) rooms_taken.clear();
  }
  rooms(const rooms&)            = delete;
  rooms& operator=(const rooms&) = delete;

  bool has_them() const { return has_them_; }

 private:
  bool has_them_;
};

// Inflates one IDAT chunk into the window and hands what comes out to `to`. False when the data is damaged.
bool inflate(const working& w, bytes in, std::size_t& at, rows& to) {
  for (;;) {
    std::size_t taken = in.size(), made = window - at;
    const tinfl_status status = tinfl_decompress(w.state, in.data(), &taken, w.dictionary, w.dictionary + at, &made,
                                                 TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_HAS_MORE_INPUT);
    to.take({w.dictionary + at, made});
    at = (at + made) & (window - 1);
    in = in.subspan(taken);
    if (status < TINFL_STATUS_DONE) return false;
    if (status != TINFL_STATUS_HAS_MORE_OUTPUT) return true;
  }
}

bool run(bytes file, rows& to, const working& w) {
  tinfl_init(w.state);
  std::size_t at = 0;
  bytes rest = after_the_signature(file);
  for (chunk c = next_chunk(rest); c.type != 0 && c.type != named("IEND"); c = next_chunk(rest)) {
    if (c.type == named("PLTE")) to.palette(c.data);
    if (c.type == named("IDAT") && !inflate(w, c.data, at, to)) return false;
  }
  return to.whole();
}

void* extra(std::size_t n) { return heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM); }

}  // namespace

bool decode(bytes file, std::span<std::uint8_t> pixels, crui::color_rule rule) {
  const form of = form_of(file);
  if (!of.readable) return false;
  if (pixels.size() < static_cast<std::size_t>(of.width) * static_cast<std::size_t>(of.height) * 2) return false;
  const rooms held;
  if (!held.has_them()) return false;
  // Two rows of the picture, whose width is its own.
  const working w{&state_room, window_room, static_cast<std::uint8_t*>(extra(of.line() * 2))};
  bool good = w.lines != nullptr;
  if (good) {
    rows to{of, {w.lines, of.line() * 2}, pixels, rule};
    good = run(file, to, w);
  }
  heap_caps_free(w.lines);
  return good;
}

}  // namespace png_rows
