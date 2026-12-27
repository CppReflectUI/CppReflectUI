// The characters of a drawn font beyond the default set: crui::ascii_plus for a few, crui::latin1 for the accents of
// Latin-1. A picture shows a price with the euro sign and a line with the middle dot.
//
//   font_extra <reference.png>
// editor-check: skip, the test reads the glyphs of a font, which the stubs do not declare

#include <crui/font.hpp>
#include <crui/crui.hpp>

#include "check.hpp"

#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {

using namespace crui::units;
using namespace std::string_view_literals;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

// The sets as text: the default 95 first, then what is added, each character once.
constexpr std::string_view latin1_text = crui::latin1;
static_assert(latin1_text.size() == crui::detail::ascii.size() + 2 * 96);
static_assert(latin1_text.starts_with(crui::detail::ascii));
static_assert(latin1_text.substr(crui::detail::ascii.size(), 2) == " "sv);
static_assert(latin1_text.ends_with("ÿ"sv));
static_assert(crui::latin1_plus<""> == latin1_text);
static_assert(crui::latin1_plus<"€">.size() == latin1_text.size() + 3);
static_assert(crui::latin1_plus<"€">.starts_with(crui::latin1));
static_assert(crui::detail::characters_of(latin1_text).size() == 95 + 96);
// Latin-1 stops at U+00FF: the Polish ł (U+0142) and the euro sign are not in it.
static_assert(crui::detail::characters_of(latin1_text).back() == 0xff);
static_assert(crui::detail::characters_of(crui::latin1_plus<"€·">).size() == 95 + 96 + 1);  // the dot is in Latin-1

// The characters of a token as JSON writes them: an escape of four digits is one character, another escaped letter is
// that letter, and what follows an escape is read too.
consteval bool reads(std::string_view written, std::string_view as) { return crui::detail::json_text(written) == as; }
static_assert(reads(R"(a)", "a"));
static_assert(reads(R"(x\u00b0C)", "x\xc2\xb0" "C"));
static_assert(reads(R"(\u20ac\u0105)", "\xe2\x82\xac\xc4\x85"));
static_assert(reads(R"(\"\\\/)", "\"\\/"));
static_assert(reads(R"(a\yb)", "ayb"));

// The font of the price and of the strength: the default set, the euro sign, the middle dot and three letters.
constexpr const lv_font_t* text_font = crui::font<barlow_ttf>(20 * px, crui::ascii_plus<"€·éÑú">);

// Latin-1 whole, at a small size to keep the build short.
constexpr const lv_font_t* accents = crui::font<barlow_ttf>(10 * px, crui::latin1);

constexpr auto ui = crui::column(
    {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
    crui::label({.text = "2.20 €", .style = {.text_font = crui::raw(text_font)}}),
    crui::label({.text = "4 of 5 · Strong", .style = {.text_font = crui::raw(text_font)}}),
    crui::label({.text = "Café Ñandú", .style = {.text_font = crui::raw(text_font)}}));

lv_font_glyph_dsc_t glyph_of(const lv_font_t* font, std::uint32_t character) {
  lv_font_glyph_dsc_t dsc{};
  lv_font_get_glyph_dsc(font, &dsc, character, 0);
  return dsc;
}

void the_sets_hold_their_glyphs() {
  for (std::uint32_t c : {0x20ACu, 0xB7u, 0xE9u, 0xD1u, 0xFAu}) check(!glyph_of(text_font, c).is_placeholder);
  check(glyph_of(text_font, 0xE8).is_placeholder);  // è was not named
  for (std::uint32_t c = 0xa0; c <= 0xff; ++c) check(!glyph_of(accents, c).is_placeholder);
  for (std::uint32_t c = ' '; c <= '~'; ++c) check(!glyph_of(accents, c).is_placeholder);
  check(glyph_of(accents, 0x20ac).is_placeholder);  // the euro sign is not in Latin-1
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    std::printf("usage: font_extra <reference.png>\n");
    return 2;
  }
  lv_init();
  lv_test_display_create(320, 240);
  the_sets_hold_their_glyphs();
  {
    auto root = crui::mount<ui>(crui::screen_active());
    check(root.has_value());
    if (root) check(lv_test_screenshot_compare(argv[1]) == LV_TEST_SCREENSHOT_RESULT_PASSED);
  }
  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
