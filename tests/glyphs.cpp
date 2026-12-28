// The rule that a font can draw every character of a fixed text (crui/detail/glyphs.hpp): which texts it judges, in
// which font, and that it says of each character what LVGL does when it looks the glyph up.
#include <crui/crui.hpp>
#include <crui/font.hpp>
#include <crui/list.hpp>
#include <crui/look.hpp>
#include <crui/mode_look.hpp>
#include <crui/repeat.hpp>
#include <crui/scaled_font.hpp>
#include <crui/scenario.hpp>
#include <crui/shown.hpp>
#include <crui/theme.hpp>

#include "check.hpp"
#include "glyphs_design.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <string_view>
#include <vector>

struct in_a_themed_program;
struct says_nothing;

// ---- the fonts ---------------------------------------------------------------------------------

namespace {

using namespace crui::units;

constexpr auto letters  = crui::font<barlow_ttf>(16 * px);
constexpr auto digits   = crui::font<barlow_ttf>(16 * px, "0123456789");
constexpr auto european = crui::font<barlow_ttf>(16 * px, crui::ascii_plus<"ąż€">);
constexpr auto title    = crui::font_of<"text.title">;
constexpr auto plain    = crui::font_of<"text.plain">;
constexpr auto reading  = crui::font_of<"text.reading">;

// A font that falls back to another, as LVGL chains them.
constexpr lv_font_t chained = [] {
  lv_font_t f = *digits;
  f.fallback = european;
  return f;
}();

}  // namespace

constexpr auto narrow = crui::theme({.dropdownlist = {.style = {.text_font = crui::raw(digits)}},
                                     .label = {.style = {.text_font = crui::raw(digits)}},
                                     .screen = {.style = {.text_font = crui::raw(european)}}});
template <>
inline constexpr auto crui::display_themes<in_a_themed_program> = crui::themes_of<narrow>;
template <>
inline constexpr crui::config crui::cfg<says_nothing>{.rules = {.undrawn_text = true}};
template <>
inline constexpr crui::mode_designs_of<crui::override> crui::mode_designs<crui::override>{};

namespace {

namespace glyphs = crui::detail::glyphs;

template <const auto& Tree, class Program = crui::override>
constexpr std::string_view told = glyphs::problems<Tree, Program>();

// Whether `all` holds `part`. Not std::string_view::contains: under a sanitizer GCC 16.2 does not compare the address
// of a stored text in constant evaluation.
consteval bool holds(std::string_view all, std::string_view part) {
  for (std::size_t from = 0; from + part.size() <= all.size(); ++from) {
    std::size_t same = 0;
    while (same < part.size() && all[from + same] == part[same]) ++same;
    if (same == part.size()) return true;
  }
  return false;
}

// Whether the rule finds exactly `count` problems, one on a line, and one of them holds `part`.
template <const auto& Tree, class Program = crui::override>
consteval bool tells(std::string_view part, int count = 1) {
  const std::string_view all = told<Tree, Program>;
  int lines = all.empty() ? 0 : 1;
  for (const char c : all) lines += c == '\n';
  return lines == count && holds(all, part);
}

// ---- which texts -------------------------------------------------------------------------------

constexpr auto lvgl_font = crui::label({.text = "Save 21.5\xC2\xB0\n\tnow"});
static_assert(told<lvgl_font>.empty());
constexpr auto polish = crui::label({.text = "Zażółć"});
static_assert(tells<polish>("the label 'Zażółć' cannot be drawn whole: LVGL's own font Montserrat has no 'ż' (U+017C), 'ó' (U+00F3), 'ł' (U+0142), 'ć' (U+0107)."));
static_assert(told<polish, says_nothing>.empty());
constexpr auto beyond = crui::label({.text = "\xF0\x9F\x98\x80"});
static_assert(tells<beyond>("(U+1F600)"));
constexpr auto not_checked = crui::group({.style = crui::glyphs_unchecked<"a test">}, crui::label({.text = "Zażółć"}));
static_assert(told<not_checked>.empty());

constexpr auto box = crui::checkbox({.ext_click_area = 24, .text = "Zgadzam się"});
static_assert(tells<box>("the checkbox 'Zgadzam się'"));
constexpr auto fixed_words = crui::label({.text_static = "się"});
static_assert(tells<fixed_words>("the label 'się'"));
constexpr auto no_text = crui::label({.style = {.text_font = crui::raw(digits)}});
static_assert(told<no_text>.empty());

constexpr auto hint = crui::textarea({.placeholder_text = "Imię", .text = "Jan", .style = {.text_font = crui::raw(letters)}});
static_assert(tells<hint>("the textarea 'Imię' cannot be drawn whole in its placeholder: its font has no 'ę' (U+0119)"));
constexpr auto hint_font = crui::textarea({.placeholder_text = "Imię", .text = "7", .style = crui::style({.text_font = crui::raw(digits)}) |
                                             crui::on("custom_first", {.text_font = crui::raw(crui::font<barlow_ttf>(16 * px, "Imię"))})});
static_assert(told<hint_font>.empty());

constexpr auto sizes = crui::roller({.options = {{"100", "75"}, "normal"}, .style = crui::style({.text_font = crui::raw(digits)}) | crui::on("selected", {.text_font = crui::raw(letters)})});
static_assert(told<sizes>.empty());
constexpr auto selected = crui::roller({.options = {{"100", "75%"}, "normal"}, .style = crui::style({.text_font = crui::raw(letters)}) | crui::on("selected", {.text_font = crui::raw(digits)})});
static_assert(tells<selected>("cannot be drawn whole in its selected row: its font has no '%' (U+0025)"));

// The list that a dropdown opens is no child of it: LVGL draws it in the font of the screen or of the theme.
constexpr auto opened = crui::dropdown({.ext_click_area = 24, .options = {"mało"}, .style = {.text_font = crui::raw(crui::font<barlow_ttf>(16 * px, "mało"))}});
static_assert(tells<opened>("cannot be drawn whole in the list that it opens: LVGL's own font Montserrat has no 'ł'"));
constexpr auto closed = crui::dropdown({.ext_click_area = 24, .options = {"1", "2€", "3"}});
static_assert(tells<closed, in_a_themed_program>("cannot be drawn whole in the list that it opens: its font has no '€'"));

enum class level { low, high };
constinit crui::state<level> chosen{level::low};
constexpr auto levels = crui::dropdown({.ext_click_area = 24, .options = crui::options_of<level>, .selected = crui::bind(chosen), .style = {.text_font = crui::raw(digits)}});
static_assert(tells<levels>("the dropdown 'low\\nhigh'"));

// Of a number that follows a state the digits and the words beside it are known; of a text nothing.
constinit crui::state<const char*> name{""};
constinit crui::state count{crui::counter{3}};
constexpr auto any_text   = crui::label({.text = crui::bind(name), .style = {.text_font = crui::raw(digits)}});
constexpr auto any_number = crui::label({.text = crui::bind(count, "{}"), .style = {.text_font = crui::raw(digits)}});
constexpr auto with_words = crui::label({.text = crui::bind(count, "{} km"), .style = {.text_font = crui::raw(digits)}});
constexpr auto no_digits  = crui::label({.text = crui::bind(count, "{}"), .style = {.text_font = crui::raw(crui::font<barlow_ttf>(16 * px, "abc"))}});
static_assert(told<any_text>.empty() && told<any_number>.empty());
static_assert(tells<with_words>("the label '0123456789 km' cannot be drawn whole: its font has no ' ' (U+0020), 'k' (U+006B), 'm' (U+006D)"));
static_assert(tells<no_digits>("'0' (U+0030)"));

// ---- which font --------------------------------------------------------------------------------

constexpr auto word = crui::label({.text = "stop"});
constexpr auto inherited = crui::group({.style = {.text_font = crui::raw(digits)}}, crui::column(word));
static_assert(tells<inherited>("the label 'stop' cannot be drawn whole: its font has no"));
constexpr auto nearer = crui::group({.style = {.text_font = crui::raw(digits)}}, crui::column({.style = {.text_font = crui::raw(letters)}}, word));
static_assert(told<nearer>.empty());

constexpr auto when_pressed = crui::label({.text = "stop", .style = crui::on("pressed", {.text_font = crui::raw(digits)})});
static_assert(tells<when_pressed>("the label 'stop'"));
constexpr auto pressed_parent = crui::button({.ext_click_area = 24, .style = crui::on("pressed", {.text_font = crui::raw(digits)})}, word);
static_assert(tells<pressed_parent>("the label 'stop'"));
constexpr auto pressed_twice = crui::label({.text = "stop", .style = crui::on("pressed", {.text_font = crui::raw(digits)}) | crui::on("pressed", {.text_font = crui::raw(letters)})});
static_assert(told<pressed_twice>.empty());

constexpr auto by_look = crui::label({.text = "88:88", .style = crui::look<"tile">});
static_assert(told<by_look>.empty());
constexpr auto look_too_small = crui::label({.text = "88.8", .style = crui::look<"tile">});
static_assert(tells<look_too_small>("its font has no '.'"));
constexpr auto by_mode = crui::label({.text = "88.8", .look = crui::mode_look<"tile">});
static_assert(tells<by_mode>("its font has no '.'"));

static_assert(told<word>.empty());
static_assert(tells<word, in_a_themed_program>("the label 'stop' cannot be drawn whole: its font has no"));
constexpr auto screen_font = crui::checkbox({.ext_click_area = 24, .text = "ąż€"});
static_assert(told<screen_font, in_a_themed_program>.empty());

constexpr auto named = crui::label({.text = "wąż", .style = {.text_font = title}});
static_assert(tells<named>("the font text.title has no 'ż' (U+017C). Add it to the typography token text.title: \"$extensions\": {\"io.github.cppreflectui\": {\"extra_characters\": \"\\u017C\"}}."));
constexpr auto degrees = crui::label({.text = "21\xC2\xB0", .style = {.text_font = title}});
static_assert(told<degrees>.empty());
constexpr auto plainly = crui::label({.text = "21\xC2\xB0", .style = {.text_font = plain}});
static_assert(tells<plainly>("the font text.plain has no"));
constexpr auto speed = crui::label({.text = "12 km/h \"\\", .style = {.text_font = reading}});
static_assert(told<speed>.empty());
constexpr auto too_much = crui::label({.text = "12 mph", .style = {.text_font = reading}});
static_assert(tells<too_much>("{\"characters\": \"...p\"}"));

constexpr auto in_a_chain = crui::label({.text = "1€", .style = {.text_font = crui::raw(&chained)}});
static_assert(told<in_a_chain>.empty());
constexpr auto off_the_chain = crui::label({.text = "1¥", .style = {.text_font = crui::raw(&chained)}});
static_assert(tells<off_the_chain>("'¥' (U+00A5)"));

// ---- a font that the compiler does not know ----------------------------------------------------

constexpr auto from_a_file = crui::label({.text = "7", .style = {.text_font = crui::raw(&from_c)}});
static_assert(tells<from_a_file>("the compiler cannot tell whether the label '7' can be drawn whole: its font is defined in another file, and no typography token names it."));
constexpr auto stated = crui::group({.style = crui::style({.text_font = crui::raw(&from_c)}) | crui::font_holds("0123456789")}, crui::label({.text = "7"}));
static_assert(told<stated>.empty());
constexpr auto stated_wrong = crui::group({.style = crui::style({.text_font = crui::raw(&from_c)}) | crui::font_holds("0123456789")}, crui::label({.text = "7%"}));
static_assert(tells<stated_wrong>("its font (crui::font_holds) has no '%'"));
// What is stated never replaces what the compiler knows.
constexpr auto stated_in_vain = crui::label({.text = "stop", .style = crui::style({.text_font = crui::raw(digits)}) | crui::font_holds("stop")});
static_assert(tells<stated_in_vain>("its font has no 's'"));

constexpr auto steps = crui::font<barlow_ttf>.sizes(16 * px, 20 * px, "0123456789", 4 * px);
constinit crui::state step{16 * px};
constexpr auto stepped = crui::label({.text = "7%", .style = crui::style({.text_font = crui::bind(steps, step)})});
static_assert(tells<stepped>("its font has no '%'"));

// ---- where ---------------------------------------------------------------------------------------

struct track_id {
  int value = 0;
};
struct track {
  track_id id;
};
constinit crui::list<track, 4> tracks;
constexpr auto playlist = crui::group(crui::each(tracks, &track::id, crui::label({.text = "Utwór"})));
static_assert(tells<playlist>("the label 'Utwór'"));

enum class page { home, about };
constinit crui::state current{page::home};
constexpr auto pages = crui::group(crui::shown(current, crui::is<page::home>(word), crui::is<page::about>(polish)));
static_assert(tells<pages>("the label 'Zażółć'"));

constinit const crui::page far_page = crui::page_of<word>;
constexpr auto plain_place = crui::group(crui::shown(current, crui::is<page::home>(far_page), crui::otherwise()));
static_assert(told<plain_place>.empty());
constexpr auto other_place = crui::group({.style = {.text_font = crui::raw(digits)}}, crui::shown(current, crui::is<page::home>(far_page), crui::otherwise()));
static_assert(tells<other_place>("a page of another file is checked in its own file, with the font of the screen"));

constexpr auto two_of_them = crui::column(polish, crui::label({.text = "się"}), polish);
static_assert(tells<two_of_them>("the label 'się'", 2));

// ---- the list of characters ----------------------------------------------------------------------

struct bounds {
  std::uint32_t first, last;
};

// Whether the ranges are exactly `expected`, after `add_range` was given each of `added`.
consteval bool same_ranges(const std::vector<glyphs::range>& got, std::initializer_list<bounds> expected) {
  if (got.size() != expected.size()) return false;
  std::size_t i = 0;
  for (const bounds& b : expected) {
    if (got[i].first != b.first || got[i].last != b.last) return false;
    ++i;
  }
  return true;
}
consteval bool joins(std::initializer_list<bounds> added, std::initializer_list<bounds> expected) {
  std::vector<glyphs::range> got;
  for (const bounds& b : added) glyphs::add_range(got, b.first, b.last);
  return same_ranges(got, expected);
}
static_assert(joins({{10, 10}, {11, 11}}, {{10, 11}}));                  // the next character joins
static_assert(joins({{10, 20}, {15, 16}}, {{10, 20}}));                  // one inside does not shorten
static_assert(joins({{10, 10}, {10, 12}}, {{10, 12}}));                  // one that starts where another does joins
static_assert(joins({{10, 10}, {12, 12}}, {{10, 10}, {12, 12}}));        // a gap stays
static_assert(joins({{20, 20}, {10, 10}}, {{10, 10}, {20, 20}}));        // an earlier one goes first

// ---- the maps of a font ----------------------------------------------------------------------------

constexpr std::uint32_t first_code = 'a';
constexpr std::uint8_t full_places[]{0, 0, 1, 0, 2};  // the second and the fourth character have no glyph
constexpr std::uint16_t sparse_places[]{0, 3};
constexpr std::uint16_t full_length = std::size(full_places);
constexpr std::uint16_t tiny_length = 2;

constexpr lv_font_fmt_txt_cmap_t full_map{.range_start = first_code, .range_length = full_length, .glyph_id_start = 0, .unicode_list = nullptr, .glyph_id_ofs_list = full_places, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL};
constexpr lv_font_fmt_txt_cmap_t tiny_map{.range_start = 'A', .range_length = tiny_length, .glyph_id_start = 0, .unicode_list = nullptr, .glyph_id_ofs_list = nullptr, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY};
constexpr lv_font_fmt_txt_cmap_t sparse_map{.range_start = '0', .range_length = 4, .glyph_id_start = 0, .unicode_list = sparse_places, .glyph_id_ofs_list = nullptr, .list_length = std::size(sparse_places), .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY};

consteval bool maps_to(const lv_font_fmt_txt_cmap_t& map, std::initializer_list<bounds> expected) {
  std::vector<glyphs::range> got;
  glyphs::add_map(got, map);
  return same_ranges(got, expected);
}
// The first character of a full map counts even with no place, one with no place does not.
static_assert(maps_to(full_map, {{'a', 'a'}, {'c', 'c'}, {'e', 'e'}}));
static_assert(maps_to(tiny_map, {{'A', 'B'}}));
static_assert(maps_to(sparse_map, {{'0', '0'}, {'3', '3'}}));

// A font with two maps, as LVGL's converter writes one: both are read.
constexpr lv_font_fmt_txt_cmap_t two_maps[]{tiny_map, sparse_map};
constexpr lv_font_fmt_txt_dsc_t two_map_descriptor{.glyph_bitmap = nullptr, .glyph_dsc = nullptr, .cmaps = two_maps, .kern_dsc = nullptr, .kern_scale = 0, .cmap_num = std::size(two_maps)};
constexpr lv_font_t of_two_maps{.dsc = &two_map_descriptor};
static_assert(glyphs::holds(glyphs::facts_of<&of_two_maps>, 'B') && glyphs::holds(glyphs::facts_of<&of_two_maps>, '3'));

// A font of a range of sizes holds the characters of its first size.
constexpr lv_font_t of_capitals{.dsc = &two_map_descriptor};
constexpr lv_font_t of_nothing{.dsc = &two_map_descriptor};
constexpr const lv_font_t* sizes_in_order[]{&of_capitals, &of_nothing};
constexpr crui::sized_font two_sizes{.fonts = sizes_in_order, .from = 0, .step = 1, .count = std::size(sizes_in_order)};
constexpr crui::detail::sized_source of_two_sizes{.font = &two_sizes, .source = nullptr, .ops = nullptr};
constexpr const void* two_sizes_source = &of_two_sizes;
static_assert(glyphs::is_same(glyphs::sized_facts<two_sizes_source, crui::override>, &glyphs::facts_of<&of_capitals>));

// A font whose characters nobody knows holds none.
static_assert(!glyphs::holds(glyphs::on_device, 'a'));

// ---- the states of a widget ------------------------------------------------------------------------

consteval bool keeps_states(std::size_t states) {
  glyphs::fonts f;
  for (std::size_t i = 0; i < states; ++i) f.add(static_cast<lv_style_selector_t>(states - i), &glyphs::on_device);
  return f.states == states && f.state[0] == states && f.state[states - 1] == 1;
}
static_assert(keeps_states(2));
static_assert(keeps_states(glyphs::fonts::most));

// ---- LVGL's own font by its address ----------------------------------------------------------------

static_assert(glyphs::is_montserrat("&lv_font_montserrat_10"));
static_assert(glyphs::is_montserrat("&lv_font_montserrat_190"));
static_assert(!glyphs::is_montserrat("&lv_font_montserrat_"));
static_assert(!glyphs::is_montserrat("&lv_font_montserrat_1/"));
static_assert(!glyphs::is_montserrat("&lv_font_montserrat_14x"));
static_assert(!glyphs::is_montserrat("&lv_font_unscii_8"));

// ---- the same as LVGL says -----------------------------------------------------------------------

struct span {
  std::uint32_t first, count;
};
// The Latin alphabets, the signs and currencies, and where icon fonts have their symbols.
constexpr std::array spans{span{1, 0x250}, span{0x2000, 0x100}, span{0xefff, 0x900}};

template <const lv_font_t* Font, std::uint32_t First, std::uint32_t Count>
constexpr std::array<bool, Count> judged = [] {
  std::array<bool, Count> out{};
  for (std::uint32_t i = 0; i < Count; ++i) out[i] = glyphs::draws(&glyphs::facts_of<Font>, First + i);
  return out;
}();

template <const lv_font_t* Font>
void says_what_lvgl_does() {
  static_assert(glyphs::facts_of<Font>.is_known());
  int drawn = 0;
  template for (constexpr span s : spans) {
    for (std::uint32_t i = 0; i < s.count; ++i) {
      const std::uint32_t c = s.first + i;
      lv_font_glyph_dsc_t glyph{};
      const bool has = c == '\n' || c == '\r' || lv_font_get_glyph_dsc(Font, &glyph, c, 0);
      if (has != judged<Font, s.first, s.count>[i]) std::printf("U+%04X: LVGL says %d\n", static_cast<unsigned>(c), has);
      check(has == judged<Font, s.first, s.count>[i]);
      drawn += has;
    }
  }
  check(drawn > 0);
}

constinit crui::frame<200, 100> frame;

constexpr auto everything = crui::column(lvgl_font, degrees, speed, by_look, in_a_chain, crui::label({.text = "ąż€", .style = {.text_font = crui::raw(european)}}));

// The tree that the rule lets pass has nothing undrawn on the screen, and the texts that it refuses have.
void agrees_with_the_check_of_a_running_program(crui::display& display) {
  auto root = crui::mount<everything>(display.screen());
  check(root.has_value());
  check(!crui::undrawn_text(display));
  check(crui::detail::character_without_glyph(LV_FONT_DEFAULT, "Zażółć") == 0x17c);
  check(crui::detail::character_without_glyph(*title, "wąż") == 0x17c);
  check(crui::detail::character_without_glyph(*plain, "21\xC2\xB0") == 0xb0);
  check(crui::detail::character_without_glyph(*reading, "12 mph") == 'p');
  check(crui::detail::character_without_glyph(&chained, "1¥") == 0xa5);
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  says_what_lvgl_does<LV_FONT_DEFAULT>();
  says_what_lvgl_does<letters>();
  says_what_lvgl_does<digits>();
  says_what_lvgl_does<european>();
  says_what_lvgl_does<*title>();
  says_what_lvgl_does<*plain>();
  says_what_lvgl_does<*reading>();
  says_what_lvgl_does<&chained>();
  agrees_with_the_check_of_a_running_program(display);
  return failures == 0 ? 0 : 1;
}
