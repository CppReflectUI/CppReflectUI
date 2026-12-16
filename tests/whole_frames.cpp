// A display that was given room for whole frames and whose panel takes them: LVGL still draws in a band, and
// the panel gets each frame once, as the lines that changed, with every pixel of those lines as the screen
// shows it.

#include <crui/crui.hpp>

#include "check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace {

using namespace crui::units;

constexpr std::int32_t width = 120;
constexpr std::int32_t height = 80;
constexpr std::int32_t band_lines = 16;
constexpr int step_ms = 40;

// Two boxes in the same rows, so that a frame that changes one must still hold the other as it is now.
constexpr std::int32_t box = 30;
constexpr std::int32_t box_top = 20;
constinit crui::state<crui::length> left_wide{box * px};
constinit crui::state<crui::length> right_wide{box * px};
constinit crui::state<crui::length> bar_tall{4 * px};

constexpr lv_color_t red{.blue = 40, .green = 40, .red = 220};
constexpr lv_color_t green{.blue = 40, .green = 200, .red = 40};
constexpr lv_color_t blue{.blue = 220, .green = 40, .red = 40};

template <const lv_color_t& Color>
constexpr auto filled = crui::style({.bg_color = crui::raw(Color), .bg_opa = crui::raw(crui::opa::cover)});

constexpr auto ui = crui::group(
    {.scrollable = false, .size = {width * px, height * px}},
    crui::group({.height = box * px, .width = crui::bind(left_wide), .x = 0 * px, .y = box_top * px, .style = filled<red>}),
    crui::group({.height = box * px, .width = crui::bind(right_wide), .x = (width / 2) * px, .y = box_top * px, .style = filled<green>}),
    crui::group({.height = crui::bind(bar_tall), .width = width * px, .x = 0 * px, .y = (box_top + box + 4) * px, .style = filled<blue>}));

// A panel as a board writes one: it copies the lines it is given to its glass. It also takes single bands,
// which a display with room for frames must not send.
struct glass_panel {
  std::vector<std::byte> glass;
  std::vector<crui::drawn_lines> frames;
  int bands = 0;

  void operator()(crui::area, std::span<const std::byte>) { ++bands; }
  void operator()(crui::drawn_lines lines) {
    if (glass.empty()) glass.resize(lines.frame.size());
    const std::size_t from = static_cast<std::size_t>(lines.first) * lines.stride;
    std::memcpy(glass.data() + from, lines.frame.data() + from, static_cast<std::size_t>(lines.count) * lines.stride);
    frames.push_back(lines);
  }
};

using screen = crui::band<width, height, band_lines>;
constinit screen band;
constinit crui::kept_frames_for<screen> room;
static_assert(crui::kept_frames_for<screen>::width == width && crui::kept_frames_for<screen>::height == height);

// What the screen shows now, drawn by LVGL in one piece, in the display's color format.
std::vector<std::byte> screen_now(crui::display& display) {
  lv_draw_buf_t* shot = lv_snapshot_take(display.screen().raw(), lv_display_get_color_format(display.raw()));
  if (shot == nullptr) return {};
  std::vector<std::byte> bytes(static_cast<std::size_t>(shot->header.stride) * shot->header.h);
  std::memcpy(bytes.data(), shot->data, bytes.size());
  lv_draw_buf_destroy(shot);
  return bytes;
}

// Whether two pictures of the screen show the same colors. The byte of a pixel that holds no color is left out.
bool same_colors(std::span<const std::byte> a, std::span<const std::byte> b, std::size_t pixel) {
  if (a.size() != b.size() || a.empty()) return false;
  const std::size_t colors = pixel == 4 ? 3 : pixel;
  for (std::size_t at = 0; at + pixel <= a.size(); at += pixel)
    if (std::memcmp(a.data() + at, b.data() + at, colors) != 0) return false;
  return true;
}

void step(crui::application& app) { app.advance(step_ms * ms), app.step(); }

void a_frame_reaches_the_panel_in_one_piece(crui::application& app) {
  glass_panel panel;
  crui::display display{app, band, panel};
  display.keep_frames(room);
  const std::size_t pixel = lv_color_format_get_size(lv_display_get_color_format(display.raw()));
  auto root = crui::mount<ui>(display.screen());
  if (!root) return check(false);

  // The first frame is the whole screen: one call, every line, and no band.
  step(app);
  check(panel.frames.size() == 1 && panel.bands == 0);
  check(panel.frames[0].first == 0 && panel.frames[0].count == height);
  check(panel.frames[0].frame.size() == panel.frames[0].stride * height);
  check(same_colors(panel.glass, screen_now(display), pixel));

  // A box changes: the panel gets its lines alone, once.
  const volatile int wider = 10;
  left_wide = (box + wider) * px;
  step(app);
  check(panel.frames.size() == 2);
  check(panel.frames[1].first >= box_top && panel.frames[1].first + panel.frames[1].count <= box_top + box);
  check(same_colors(panel.glass, screen_now(display), pixel));

  // The other box, in the same rows: its frame is the other of the two, and holds the first box as it is now.
  right_wide = (box + wider) * px;
  step(app);
  check(panel.frames.size() == 3);
  check(panel.frames[2].frame.data() != panel.frames[1].frame.data());
  check(same_colors(panel.glass, screen_now(display), pixel));
  check(same_colors(panel.frames[2].frame, screen_now(display), pixel));

  // Rows that the frame before did not touch, then the first box again, and both frames stay whole.
  bar_tall = 12 * px;
  step(app);
  check(same_colors(panel.frames.back().frame, screen_now(display), pixel));
  left_wide = box * px;
  step(app);
  check(same_colors(panel.frames.back().frame, screen_now(display), pixel));
  right_wide = box * px;
  bar_tall = 4 * px;
  step(app);
  check(same_colors(panel.frames.back().frame, screen_now(display), pixel));
  check(same_colors(panel.glass, screen_now(display), pixel));
  check(panel.bands == 0);

  // Nothing changed: the panel is not called.
  const std::size_t frames = panel.frames.size();
  step(app);
  check(panel.frames.size() == frames);
}

// A panel that takes bands only gets bands, with room or without.
struct band_only {
  int bands = 0;
  void operator()(crui::area, std::span<const std::byte>) { ++bands; }
};

void a_panel_of_bands_keeps_its_bands(crui::application& app) {
  band_only panel;
  crui::display display{app, band, panel};
  display.keep_frames(room);
  auto root = crui::mount<ui>(display.screen());
  if (!root) return check(false);
  step(app);
  check(panel.bands == height / band_lines);
}

}  // namespace

int main() {
  crui::application app;
  a_frame_reaches_the_panel_in_one_piece(app);
  a_panel_of_bands_keeps_its_bands(app);
  return failures == 0 ? 0 : 1;
}
