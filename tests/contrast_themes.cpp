// The themes that a program declares (crui::display_themes): its text is checked with each, a display starts with the
// first, and a tree is mounted only where one of them is. Run with a case's name, it breaks that rule.
#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/mode_look.hpp>
#include <crui/signal.hpp>
#include <crui/theme.hpp>

#include "check.hpp"
#include "contrast_told.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark, crui::signal::day>;

namespace {

using namespace crui::units;

// Signal's own text colour follows the theme, so it can be read in both.
constexpr auto ui = crui::button({.ext_click_area = 24}, crui::label({.id = "words", .text = "Save"}));
static_assert(told<ui>.empty());

// White is readable on the dark look and not on the other.
constexpr auto white_text = crui::label({.text = "Save", .style = {.text_color = crui::raw(crui::rgb(0xffffff))}});
static_assert(tells<white_text>("in the theme crui::signal::day: #ffffff on"));
static_assert(!tells<white_text>("crui::signal::dark"));

constexpr auto other = crui::theme({.label = {.style = {.text_opa = crui::raw(100 * pct)}}});

enum class mode { dark, day };
constinit crui::state<mode> shown{mode::dark};
constinit crui::frame<64, 64> frame;

int mounts_with(crui::theme_styles theme) {
  crui::application app;
  crui::display display{app, frame, theme};
  auto root = crui::mount<ui>(display.screen());
  std::printf("no contract violation\n");
  return root ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::strcmp(argv[1], "another_theme") == 0) return mounts_with(other);
  if (argc == 2 && std::strcmp(argv[1], "no_theme") == 0) return mounts_with({});
  if (argc == 2 && std::strcmp(argv[1], "mounted_again") == 0) {
    static constinit crui::mounted<ui> kept;
    crui::application app;
    crui::display display{app, frame, other};
    (void)kept.mount(display.screen());
    std::printf("no contract violation\n");
    return 0;
  }

  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  check(root.has_value());
  const auto on_dark = lv_obj_get_style_text_color(root->get<"words">().raw(), LV_PART_MAIN);
  root.unmount();

  // Each theme that the display changes to is a declared one.
  display.follow(shown, {crui::signal::dark, crui::signal::day});
  shown = mode::day;
  check(root.mount(display.screen()).has_value());
  const auto on_day = lv_obj_get_style_text_color(root->get<"words">().raw(), LV_PART_MAIN);
  check(!lv_color_eq(on_dark, on_day));
  return failures == 0 ? 0 : 1;
}
