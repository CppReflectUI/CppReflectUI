// crui/icons.hpp: the names of Phosphor's icons as text, checked where they are written.
#include <crui/icons.hpp>
#include <crui/crui.hpp>

#include "check.hpp"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>

namespace {

using namespace std::string_view_literals;

// An icon is one character of the private use area, in UTF-8: three bytes.
static_assert(std::string_view{crui::glyph<"arrow-left">} == "\xee\x81\x98"sv);  // U+E058
static_assert(std::string_view{crui::glyph<"check">} == "\xee\x86\x82"sv);       // U+E182
static_assert(std::string_view{crui::glyph<"gear">} == "\xee\x89\xb0"sv);        // U+E270
static_assert(std::string_view{crui::glyph<"plus">} == "\xee\x8f\x94"sv);        // U+E3D4
static_assert(std::string_view{crui::glyph<"x">} == "\xee\x93\xb6"sv);           // U+E4F6
static_assert(std::string_view{crui::glyph<"caret-down">} == "\xee\x84\xb6"sv);  // U+E136

// The first and the last of the table, and a name that is the beginning of another.
static_assert(std::string_view{crui::glyph<"acorn">} == "\xee\xae\x9a"sv);       // U+EB9A
static_assert(crui::detail::code_of_icon("activity") == 0xe000);
static_assert(crui::detail::code_of_icon("arrow-line-down") == 0xe05c);
static_assert(crui::detail::code_of_icon("arrow-line-down-left") == 0xe05e);
static_assert(crui::detail::code_of_icon("arrow-line-dow") == 0);
static_assert(crui::detail::code_of_icon("") == 0);
static_assert(crui::detail::code_of_icon("ARROW-LEFT") == 0);

// The names offered for a wrong one: the first line of the table too, and only names at most three
// letters longer or shorter, both edges included.
consteval bool nearest_are(std::string_view wanted, std::initializer_list<std::string_view> names) {
  return std::ranges::equal(crui::detail::nearest_icons(wanted), names);
}
static_assert(nearest_are("acorn", {"acorn", "coin", "alarm", "alien", "anchor"}));
static_assert(nearest_are("x", {"x", "at", "axe", "pi", "bag"}));
static_assert(nearest_are("xxxxx", {"axe", "exam", "taxi", "acorn", "alarm"}));
static_assert(nearest_are("union", {"union", "unite", "alien", "coin", "function"}));
static_assert(crui::detail::nearest_icons("the-gear-icon-at-the-top-right-corner").empty());

// The characters of a font of several icons, in the order named.
static_assert(crui::glyphs<"arrow-left", "check"> == "\xee\x81\x98\xee\x86\x82"sv);
static_assert(crui::glyphs<"gear"> == std::string_view{crui::glyph<"gear">});

// The names of a typography token, with spaces between them: each word is one icon, extra spaces are none.
consteval bool icons_named(std::string_view names, std::initializer_list<std::string_view> each) {
  std::string expected;
  for (const std::string_view name : each) expected += crui::detail::glyph_text(name);
  return crui::detail::text_of_icons<void>(names) == expected;
}
static_assert(icons_named("", {}));
static_assert(icons_named("gear", {"gear"}));
static_assert(icons_named("arrow-left check gear", {"arrow-left", "check", "gear"}));
static_assert(icons_named("  arrow-left   check  ", {"arrow-left", "check"}));

// The text of an icon is what a label shows.
constexpr auto ui = crui::label({.text = crui::glyph<"gear">});
constexpr auto part = crui::icon<"arrow-left">({.size = {24 * crui::units::px, 24 * crui::units::px}});
constexpr auto bare = crui::icon<"check">();

// A code point below 0x800 has two bytes (no icon is there; the encoder is the same for any text).
static_assert(crui::detail::utf8_of(0xb0) == "\xc2\xb0"sv);
static_assert(crui::detail::utf8_of(0x7ff) == "\xdf\xbf"sv);
static_assert(crui::detail::utf8_of(0x800) == "\xe0\xa0\x80"sv);
static_assert(crui::detail::utf8_of(0xffff) == "\xef\xbf\xbf"sv);

}  // namespace

constexpr auto both = crui::row(
  {.style = crui::glyphs_unchecked<"this test reads the texts and draws none">}, crui::icon<"arrow-left">({.id = "back"}), crui::icon<"gear">({.id = "gear"}));

int main() {
  check(std::strlen(crui::glyph<"gear">) == 3);
  lv_init();
  lv_test_display_create(320, 240);
  {
    auto root = crui::mount<both>(crui::screen_active());
    check(root.has_value());
    if (root) {
      check(std::string_view{crui::view<"label">{root->get<"back">().raw()}.get<"text">()} == "\xee\x81\x98");
      check(std::string_view{crui::view<"label">{root->get<"gear">().raw()}.get<"text">()} == "\xee\x89\xb0");
    }
  }
  lv_deinit();
  return failures;
}
