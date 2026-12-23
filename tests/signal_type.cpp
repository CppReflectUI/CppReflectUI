// crui/signal_type.hpp: Signal's typefaces, and the Signal themes that set text in them.
//
//   signal_type <dark reference.png> <day reference.png>

#include <crui/crui.hpp>
#include <crui/signal_type.hpp>

#include "check.hpp"

// The header says that it was read, and that crui/signal_fonts.hpp, which gives the same names, was not.
static_assert(crui::detail::included<"crui/signal_type.hpp"> && !crui::detail::included<"crui/signal_fonts.hpp">);

#include <cstdint>
#include <cstdio>
#include <string_view>

// The themes of this test's displays, which the check of the text reads.
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark_with_type, crui::signal::day_with_type>;

namespace {

using namespace crui::units;

constexpr auto text = crui::signal::type_tokens.text;

// The tokens are Signal's: design/signal/tokens.design.json, "type". `line` is the line
// height in pixels, which the token holds as a multiple of the size.
consteval bool is(const crui::token<crui::typography_token>& t, std::string_view family, int size, int weight, int line,
                  int spacing = 0) {
  return t->font_family == family && t->font_size == size * px && t->font_weight == weight &&
         static_cast<int>(size * t->line_height + 0.5) == line && t->letter_spacing == spacing * px;
}
static_assert(*crui::signal::type_tokens.font.display == "Barlow Condensed" && *crui::signal::type_tokens.font.text == "Barlow");
static_assert(is(text.numeral_2xl, "Barlow Condensed", 208, 700, 176) && is(text.numeral_xl, "Barlow Condensed", 104, 700, 94));
static_assert(is(text.numeral_l, "Barlow Condensed", 72, 700, 66) && is(text.numeral_m, "Barlow Condensed", 40, 700, 40));
// Capitals with wide spacing: 8 percent of the size, in whole pixels.
static_assert(is(text.title, "Barlow Condensed", 24, 600, 28, 2) && is(text.label, "Barlow Condensed", 16, 700, 20, 1));
static_assert(is(text.body, "Barlow", 16, 500, 22) && is(text.caption, "Barlow", 13, 500, 18));

static_assert(!crui::signal::dark_with_type.empty() && !crui::signal::day_with_type.empty());

// What a program makes itself: a style of the full typeface, and a numeral.
constexpr auto title = crui::signal::type(text.title);
constexpr auto reading = crui::signal::numerals(text.numeral_m);
// The fonts of the themes, made again from their tokens. The same file, size and
// characters are one font in memory. They are compared at run time: under a sanitizer
// GCC 16.2 does not compare two static addresses in a constant expression.
constexpr auto body_again = crui::signal::type(text.body);
constexpr auto label_again = crui::signal::type(text.label);

// Barlow and Barlow Condensed: 1000 units to the em, ascender 1000, descender -200.
static_assert((*crui::signal::body_font)->line_height == 20 && (*crui::signal::label_font)->line_height == 20);
static_assert((*title)->line_height == 29 && (*reading)->line_height == 48);

constexpr auto ui = crui::column({.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}})[
    crui::label({.id = "title", .text = "TANK 2 LEVEL", .style = {.text_font = title}}),
    crui::label({.id = "reading", .text = "72.5 %", .style = {.text_font = reading}}),
    crui::label({.id = "body", .text = "Refill below 20 percent."}),
    crui::button({.id = "start"})[crui::label({.id = "word", .text = "START"})]];

constinit crui::frame<320, 240> frame;

const lv_font_t* font_of(lv_obj_t* o) { return lv_obj_get_style_text_font(o, LV_PART_MAIN); }

std::uint16_t width_of(const lv_font_t* font, std::uint32_t character) { return lv_font_get_glyph_width(font, character, 0); }

bool has(const lv_font_t* font, std::uint32_t character) {
  lv_font_glyph_dsc_t dsc{};
  return lv_font_get_glyph_dsc(font, &dsc, character, 0) && !dsc.is_placeholder;
}

// Each font is the file, the size and the characters that its token and its typeface name.
void fonts_are_the_tokens() {
  const lv_font_t* body = *crui::signal::body_font;
  const lv_font_t* label = *crui::signal::label_font;
  check(body == *body_again && label == *label_again && body != label);
  // An M at 16 px: 11 px wide in Barlow Medium, 9 px in Barlow Condensed Bold.
  check(width_of(body, 'M') == 11 && width_of(label, 'M') == 9);
  // The same letter at 24 px in Barlow Condensed SemiBold.
  check(width_of(*title, 'M') == 13);
  check(has(body, ' ') && has(body, '~') && has(label, ' ') && has(label, '~') && has(*title, '~'));

  // A numeral font holds sixteen characters: the ten digits and these six, the degree
  // sign among them.
  for (std::uint32_t digit = '0'; digit <= '9'; ++digit) check(has(*reading, digit));
  for (const std::uint32_t character : {0x2eu, 0x3au, 0x2du, 0x25u, 0xb0u, 0x20u}) check(has(*reading, character));
  check(static_cast<const lv_font_fmt_txt_dsc_t*>((*reading)->dsc)->cmaps[0].list_length == 16);
  check(!has(*reading, 'A') && !has(*reading, '/') && !has(*reading, ','));
  check(width_of(*reading, '7') == 16);  // at 40 px
}

// The fonts a theme gives: `body` to all text, `label` to the text of a button.
void sets_text(crui::theme_styles theme, const char* reference) {
  crui::application app;
  crui::display display{app, frame, theme};
  lv_obj_t* screen = display.screen().raw();
  const lv_font_t* body = *crui::signal::body_font;
  const lv_font_t* label = *crui::signal::label_font;

  // Text is inherited: a label takes the font of the screen through any box it is in,
  // and the font of a button through a box in that button.
  lv_obj_t* box = lv_obj_create(screen);
  check(font_of(screen) == body && font_of(box) == body);
  check(font_of(lv_label_create(screen)) == body && font_of(lv_label_create(box)) == body);
  lv_obj_t* button = lv_button_create(box);
  check(font_of(button) == label && font_of(lv_label_create(button)) == label);
  check(font_of(lv_label_create(lv_obj_create(button))) == label);
  // The text of a button is spaced as `label` says; other text is not.
  check(lv_obj_get_style_text_letter_space(button, LV_PART_MAIN) == 1);
  check(lv_obj_get_style_text_letter_space(lv_label_create(button), LV_PART_MAIN) == 1);
  check(lv_obj_get_style_text_letter_space(lv_label_create(screen), LV_PART_MAIN) == 0);
  // A widget that the theme leaves to LVGL has the font of the screen too.
  check(font_of(lv_checkbox_create(screen)) == body);
  lv_obj_clean(screen);

  auto root = crui::mount<ui>(display.screen());
  check(root.has_value());
  if (!root) return;
  check(font_of(root->get<"body">().raw()) == body);
  check(font_of(root->get<"start">().raw()) == label && font_of(root->get<"word">().raw()) == label);
  // A node has the last word.
  check(font_of(root->get<"title">().raw()) == *title && font_of(root->get<"reading">().raw()) == *reading);
  check(lv_test_screenshot_compare(reference) == LV_TEST_SCREENSHOT_RESULT_PASSED);
  // A line of text is as high as its font, once the screen is laid out.
  check(lv_obj_get_height(root->get<"body">().raw()) == 20 && lv_obj_get_height(root->get<"word">().raw()) == 20);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 3) {
    std::printf("usage: signal_type <dark reference.png> <day reference.png>\n");
    return 2;
  }
  fonts_are_the_tokens();
  sets_text(crui::signal::dark_with_type, argv[1]);
  sets_text(crui::signal::day_with_type, argv[2]);
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
