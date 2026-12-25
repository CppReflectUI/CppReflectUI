// A sized font of crui::font: fonts of a range of sizes, and a style whose font follows the state
// that says the size. Each check reads the font LVGL has on the widget.

#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/font.hpp>

#include "check.hpp"

// Drawn in tests/sized_font_file.cpp.
extern const crui::sized_font shared_digits;

namespace {

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

constinit crui::frame<200, 100> frame;

// 20, 24 and 28 px.
constexpr auto digits = crui::font<barlow_ttf>.sizes(20 * px, 28 * px, "0123456789", 4 * px);
static_assert(digits.count == 3);

constinit crui::state tile{20 * px};

constexpr auto screen_tree = crui::group(
  crui::label({.id = "sized", .text = "12", .style = crui::style({.text_font = crui::bind(digits, tile)})})
);

void the_font_follows_the_size(crui::display& display) {
  auto root = crui::mount<screen_tree>(display.screen());
  if (!root) return check(false);
  lv_obj_t* label = root->get<"sized">().raw();
  const auto shown = [&] { return lv_obj_get_style_text_font(label, LV_PART_MAIN); };
  // The size of a font is told by its line, which grows with it.
  const lv_font_t* small = digits.fonts[0];
  const lv_font_t* middle = digits.fonts[1];
  const lv_font_t* large = digits.fonts[2];
  check(small->line_height < middle->line_height && middle->line_height < large->line_height);
  check(shown() == small);
  // Sizes the compiler cannot fold.
  const volatile int step = 4;
  tile = (20 + step) * px;
  check(shown() == middle);
  tile = (20 + step + 3) * px;  // between two sizes: the smaller font
  check(shown() == middle);
  tile = (20 + 2 * step) * px;
  check(shown() == large);
  tile = (20 + 9 * step) * px;  // above the range
  check(shown() == large);
  tile = step * px;  // below it
  check(shown() == small);
}

// A computed says the size as a state does, and a widget that goes takes its watcher with it.
constinit crui::state zoom{crui::counter{0}};
constinit crui::computed zoomed{[](crui::counter z) { return (20 + z.value) * px; }, zoom};

constexpr auto computed_tree = crui::group(
  crui::label({.id = "sized", .text = "12", .style = crui::style({.text_font = crui::bind(digits, zoomed)})})
);

void a_computed_says_the_size(crui::display& display) {
  {
    auto root = crui::mount<computed_tree>(display.screen());
    if (!root) return check(false);
    lv_obj_t* label = root->get<"sized">().raw();
    zoom = crui::counter{8};
    check(lv_obj_get_style_text_font(label, LV_PART_MAIN) == digits.fonts[2]);
  }
  zoom = crui::counter{0};  // no watcher is left to run
  check(crui::detail::first_node_of(display.screen().raw()) == nullptr);
}

constinit crui::state shared_size{20 * px};

constexpr auto shared_tree = crui::group(
  crui::label({.id = "sized", .text = "12", .style = crui::style({.text_font = crui::bind(shared_digits, shared_size)}) | crui::font_holds("0123456789")})
);

void a_font_of_another_file_follows_too(crui::display& display) {
  auto root = crui::mount<shared_tree>(display.screen());
  if (!root) return check(false);
  lv_obj_t* label = root->get<"sized">().raw();
  check(shared_digits.count == 2);
  check(lv_obj_get_style_text_font(label, LV_PART_MAIN) == shared_digits.fonts[0]);
  shared_size = 24 * px;
  check(lv_obj_get_style_text_font(label, LV_PART_MAIN) == shared_digits.fonts[1]);
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  the_font_follows_the_size(display);
  a_computed_says_the_size(display);
  a_font_of_another_file_follows_too(display);
  return failures == 0 ? 0 : 1;
}
