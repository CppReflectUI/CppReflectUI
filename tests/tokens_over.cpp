// lv::tokens_over: a token file whose aliases name the tokens of the files it refers to. The project file
// tests/data/over_project.json names the colours of over_day.json or over_dark.json, which have one shape,
// as Signal's day.json and dark.json do; tests/data/over_project.resolver.json names the same files for
// design tools and tools/check_tokens.py. docs/tokens.md shows this file; the rules of the lookup are
// checked in tests/tokens_over_values.cpp, which the editor does not read.
#include <lv/look.hpp>
#include <lv/lv.hpp>
#include <lv/mode_look.hpp>

#include "check.hpp"

#include <cstdint>
#include <cstdio>

namespace {

//! [over]
constexpr char project_json[] = {
#embed "over_project.json"
    , 0};
constexpr char day_document[] = {
#embed "over_day.json"
    , 0};
constexpr char dark_document[] = {
#embed "over_dark.json"
    , 0};

constexpr auto day = lv::tokens_over<project_json, day_document>;
constexpr auto dark = lv::tokens_over<project_json, dark_document>;
//! [over]

struct day_design {};
struct dark_design {};

}  // namespace

// The two readings are the two designs of lv::mode_look, as the coffee machine's are.
//! [modes]
template <>
inline constexpr lv::design_of<decltype(day)> lv::design<day_design>{.tokens = day};
template <>
inline constexpr lv::design_of<decltype(dark)> lv::design<dark_design>{.tokens = dark};
template <>
inline constexpr lv::mode_designs_of<day_design, dark_design> lv::mode_designs<lv::override>{};
//! [modes]

namespace {

constexpr auto tile_ui = lv::box({.id = "tile", .look = lv::mode_look<"tile">});

lv_color_t bg(lv_obj_t* o) { return lv_obj_get_style_bg_color(o, LV_PART_MAIN); }

bool is_rgb(lv_color_t c, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
  return c.red == r && c.green == g && c.blue == b;
}

}  // namespace

int main() {
  lv_init();
  lv_test_display_create(320, 240);
  {
    auto root = lv::mount<tile_ui>(lv::screen_active());
    check(root.has_value());
    if (root) check(is_rgb(bg(root->root().raw()), 0xff, 0xff, 0xff));  // day, the first mode
  }
  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
