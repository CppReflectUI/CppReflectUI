// crui::tokens_over, the rules of the lookup, checked by the compiler (tests/tokens_over.cpp has the program).
// The editor stubs hold no colour, so the editor check does not read this file.
#include <crui/crui.hpp>

#include <cstdint>
#include <meta>
#include <type_traits>

namespace {

constexpr char project_json[] = {
#embed "over_project.json"
    , 0};
constexpr char day_document[] = {
#embed "over_day.json"
    , 0};
constexpr char dark_document[] = {
#embed "over_dark.json"
    , 0};

constexpr auto day = crui::tokens_over<project_json, day_document>;
constexpr auto dark = crui::tokens_over<project_json, dark_document>;

constexpr bool is_rgb(lv_color_t c, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
  return c.red == r && c.green == g && c.blue == b;
}

// An alias with no type of its own takes the type of the token it names in the other file.
static_assert(std::is_same_v<decltype(day.tile.bg_color), crui::token<lv_color_t>>);
static_assert(std::is_same_v<decltype(day.tile.height), crui::token<crui::length>>);
// The project's own group "color" holds no "surface": the alias goes on to the other file.
static_assert(is_rgb(*day.tile.bg_color, 0xff, 0xff, 0xff) && is_rgb(*dark.tile.bg_color, 0x20, 0x20, 0x20));
static_assert(*day.tile.height == crui::length::px(48));
// An alias inside the other file is resolved there: {color.border} is {color.line}.
static_assert(is_rgb(*day.tile.border_color, 0x10, 0x10, 0x10) && is_rgb(*dark.tile.border_color, 0xe0, 0xe0, 0xe0));
// ...and against the whole scope, the project first: the other file's {color.brand} is the project's.
static_assert(is_rgb(*day.tile.text_color, 0x33, 0x66, 0xff) && is_rgb(*dark.tile.text_color, 0x33, 0x66, 0xff));
// A path in both files: the project's token wins (allow.shadowed_tokens is true by default).
static_assert(is_rgb(*day.tile.outline_color, 0x12, 0x34, 0x56));
// The struct holds the project's groups only.
template <class T>
concept has_surface = requires(T t) { t.color.surface; };
static_assert(!has_surface<decltype(day)> && requires { day.color.brand; });
// One project file read over two files of one shape gives two readings with the same members.
static_assert(std::meta::nonstatic_data_members_of(^^decltype(day.tile), std::meta::access_context::unchecked()).size() ==
              std::meta::nonstatic_data_members_of(^^decltype(dark.tile), std::meta::access_context::unchecked()).size());

}  // namespace

int main() { return 0; }
