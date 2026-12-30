// crui::theme: the list of a theme's styles and which theme a display holds. These stand in a file of their
// own because tests/theme.cpp is the probe `theme` of the nightly compile cost: each theme made there moves it.

#include <crui/crui.hpp>
#include <crui/theme.hpp>

#include "check.hpp"

#include <cstddef>
#include <cstdint>
#include <meta>
#include <type_traits>

namespace {

using namespace crui::units;

// The list of a theme's styles: its own, or the end alone for a theme that sets nothing.
constexpr auto one_style = crui::theme({.bar = {.style = {.radius = crui::raw(1 * px)}}});
constexpr auto two_styles = crui::theme({.bar = {.style = {.radius = crui::raw(1 * px)}}, .toggle = {.style = {.radius = crui::raw(2 * px)}}});
using access = crui::detail::theme_access;
static_assert(access::entries(crui::theme_styles{}) == &access::none);
static_assert(access::entries(one_style) == access::first(one_style));
static_assert(access::count(one_style) == 1 && access::count(two_styles) == 2);

// A display starts with the first theme that a program declares, and with none when it declares none.
template <const crui::theme_styles&... T>
using declared = crui::detail::declared_themes<crui::detail::theme_list<T...>>;
static_assert(access::count(declared<one_style, two_styles>::first()) == 1);
static_assert(access::count(declared<two_styles, one_style>::first()) == 2);
static_assert(declared<>::first().empty());

// Each layer that crui::on adds is a style of its own, after the look's.
constexpr auto layered = crui::theme({.button = {.style = crui::style({.radius = crui::raw(1 * px)}) | crui::on("pressed", {.radius = crui::raw(2 * px)}) |
                                                          crui::on("checked", {.radius = crui::raw(3 * px)})}});
static_assert(access::count(layered) == 3);

// A name that is no kind of widget has no class.
static_assert(crui::detail::widget_classes<void>::of("aaa") == std::meta::info{});

// What the check of a text is worked out for, without a theme of the program's: LVGL's display.
static_assert(std::is_same_v<crui::detail::lvgl_alone::display, lv_display_t>);

constinit crui::frame<64, 48> frame;

// Stand-ins for the lists of three themes: only their addresses matter, in the order of the array.
constinit crui::detail::theme_entry lists[3]{};

// Whether the display is told to hold one of the first `count` of `themes`, while its theme keeps `held`.
bool shows(crui::display& display, lv_theme_t* theme, const void* held, const crui::detail::theme_entry* const* themes, std::size_t count) {
  lv_theme_set_user_data(theme, const_cast<void*>(held));
  lv_display_set_theme(display.raw(), theme);
  return crui::detail::holds_a_theme_of(display.screen().raw(), themes, count);
}

const void* shifted(const void* p, std::intptr_t by) { return reinterpret_cast<const void*>(reinterpret_cast<std::uintptr_t>(p) + static_cast<std::uintptr_t>(by)); }

// A theme of the test's own that styles nothing. A function, not a lambda: GCC's analyzer reports a null `this` in
// the function a lambda converts to.
void styles_nothing(lv_theme_t*, lv_obj_t*) {}

void tells_which_theme_a_display_holds() {
  crui::application app;
  crui::display display{app, frame};
  lv_theme_t* theme = lv_theme_create();
  lv_theme_set_apply_cb(theme, &styles_nothing);
  const crui::detail::theme_entry* const middle[] = {&lists[1]};
  check(shows(display, theme, &lists[1], middle, 1));
  check(!shows(display, theme, &lists[0], middle, 1));
  check(!shows(display, theme, &lists[2], middle, 1));

  const crui::detail::theme_entry* const both[] = {&lists[0], &lists[1]};
  check(shows(display, theme, &lists[1], both, 2));
  check(!shows(display, theme, &lists[1], both, 1));  // only the first `count`

  // None declared: LVGL's look, which is no theme, or a theme that sets nothing.
  const void* const plain = &crui::detail::theme_access::none;
  check(shows(display, theme, plain, nullptr, 0));
  check(shows(display, theme, nullptr, nullptr, 0));
  check(!shows(display, theme, shifted(plain, -1), nullptr, 0));
  check(!shows(display, theme, shifted(plain, 1), nullptr, 0));
  lv_display_set_theme(display.raw(), nullptr);
  check(crui::detail::holds_a_theme_of(display.screen().raw(), nullptr, 0));
  lv_theme_delete(theme);
}

}  // namespace

int main() {
  tells_which_theme_a_display_holds();
  return failures;
}
