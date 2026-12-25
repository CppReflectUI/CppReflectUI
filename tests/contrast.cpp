// The rule that every text can be read (crui/detail/contrast.hpp): what it accepts, what it finds, and that the two
// colours in its message are the ones that LVGL draws. A tree is judged at compile time; the trees that the rule
// refuses are built here through the door that crui::shown uses, because crui::mount would not compile.
#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/navigator.hpp>
#include <crui/shown.hpp>

#include "check.hpp"
#include "contrast_told.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string_view>

namespace {

using namespace crui::units;
using namespace std::string_view_literals;

constexpr auto colour(std::uint32_t hex) { return crui::raw(crui::rgb(hex)); }
constexpr auto all = crui::raw(100 * pct);

constexpr auto black = colour(0x000000);
constexpr auto white = colour(0xffffff);
constexpr auto night = colour(0x202020);
constexpr auto grey  = colour(0x808080);

constexpr auto card(const auto& ground, const auto&... children) {
  return crui::group({.size = {100 * px, 60 * px}, .style = {.bg_color = ground, .bg_opa = all}}, children...);
}
constexpr auto words(const auto& color) { return crui::label({.text = "Save", .style = {.text_color = color}}); }

// ---- the limits ------------------------------------------------------------------------------

// #767676 on white is 4.54 to 1 and #777777 is 4.48: the pair around the limit of WCAG 1.4.3.
constexpr auto just_enough = card(white, words(colour(0x767676)));
constexpr auto just_short  = card(white, words(colour(0x777777)));
static_assert(told<just_enough>.empty());
static_assert(tells<just_short>("#777777 on #ffffff is a contrast of 4.4, and text needs 4.5"));

// #949494 on white is 3.03 to 1 and #959595 is 2.99: the pair around the limit of 1.4.11, for an icon.
constexpr auto mark(const auto& color) { return card(white, crui::icon<"plus">({.style = {.text_color = color}})); }
constexpr auto icon_enough = mark(colour(0x949494));
constexpr auto icon_short  = mark(colour(0x959595));
static_assert(told<icon_enough>.empty());
static_assert(tells<icon_short>("the label that shows an icon"));
static_assert(tells<icon_short>("an icon needs 3"));

// ---- turned off ------------------------------------------------------------------------------

struct relaxed;

}  // namespace

template <>
inline constexpr crui::config crui::cfg<relaxed>{.rules = {.unreadable_text = true}};

namespace {

static_assert(crui::detail::contrast::unreadable<just_short, relaxed>.empty());

// ---- statements ------------------------------------------------------------------------------

constexpr auto over_picture(const auto& style) {
  return card(night, crui::image({.src = "A:none.png"}), crui::label({.align = "center", .text = "Berlin", .style = style}));
}
constexpr auto bright = crui::style({.text_color = white});

constexpr auto not_stated   = over_picture(bright);
constexpr auto stated       = over_picture(bright | crui::text_ground(night));
constexpr auto stated_range = over_picture(bright | crui::text_ground(black, colour(0x606060)));
constexpr auto stated_wrong = over_picture(bright | crui::text_ground(black, colour(0x909090)));
constexpr auto unchecked    = over_picture(bright | crui::contrast_unchecked<"the user picks the photo">);
static_assert(tells<not_stated>("a picture may lie under it"));
static_assert(told<stated>.empty());
static_assert(told<stated_range>.empty());
static_assert(tells<stated_wrong>("#ffffff on #000000 to #909090"));
static_assert(told<unchecked>.empty());

// The indicator of a slider moves under what the slider holds. A ground between them hides it.
constexpr auto on_a_slider = crui::slider({.value = {40, false}}, words(black));
constexpr auto card_on_a_slider = crui::slider({.value = {40, false}}, card(white, words(black)));
constexpr auto stated_slider = crui::slider({.value = {40, false}, .style = crui::text_ground(white)}, words(black));
static_assert(tells<on_a_slider>("the indicator of a slider, a bar or a switch moves under it"));
static_assert(told<card_on_a_slider>.empty());
static_assert(told<stated_slider>.empty());

// The ground of one state: a text over a picture that another state shows darker, and the text bright with it.
constexpr auto by_state(const auto& style) {
  return crui::group({.size = {100 * px, 60 * px}}, crui::label({.alt = true, .text = "Berlin", .style = style}));
}
constexpr auto day_and_night = crui::style({.text_color = black}) | crui::on("alt", {.text_color = white}) |
                               crui::text_ground(white);
constexpr auto a_ground_each   = by_state(day_and_night | crui::on("alt", crui::text_ground(night)));
constexpr auto one_ground_only = by_state(day_and_night);
static_assert(told<a_ground_each>.empty());
static_assert(tells<one_ground_only>("#ffffff on #ffffff"));
static_assert(tells<one_ground_only>("in the state alt"));

// Between a dark and a light end lies a grey that the text is, whatever its colour.
constexpr auto stated_all = over_picture(crui::style({.text_color = grey}) | crui::text_ground(black, white));
static_assert(tells<stated_all>("is a contrast of 1.0"));

// A statement holds for the widgets in the one that says it, until one of them draws a ground of its own.
constexpr auto unchecked_group = crui::group({.style = crui::contrast_unchecked<"a test">}, words(white));
constexpr auto unchecked_outer = crui::group({.style = crui::contrast_unchecked<"a test">}, card(white, words(white)));
static_assert(told<unchecked_group>.empty());
static_assert(tells<unchecked_outer>("#ffffff on #ffffff"));

// It holds for the parts of its widget, which draw text on a ground of their own.
constexpr auto rows = crui::style({.text_color = black}) |
                      crui::on("selected", {.bg_color = white, .bg_opa = all, .text_color = white});
constexpr auto roller           = card(white, crui::roller({.style = rows}));
constexpr auto unchecked_roller = card(white, crui::roller({.style = rows | crui::contrast_unchecked<"a test">}));
static_assert(tells<roller>("the selected row of the roller"));
static_assert(told<unchecked_roller>.empty());

// More states than the rule goes through, and a reason not to.
constexpr auto many_states = crui::label({
  .text  = "Save",
  .style = crui::style({.text_color = black}) | crui::on("alt", {.text_opa = all}) | crui::on("checked", {.text_opa = all}) |
           crui::on("edited", {.text_opa = all}) | crui::on("focus_key", {.text_opa = all}) | crui::on("focused", {.text_opa = all}) |
           crui::on("hovered", {.text_opa = all}) | crui::on("pressed", {.text_opa = all}) | crui::on("scrolled", {.text_opa = all}) |
           crui::contrast_unchecked<"a test">,
});
static_assert(told<many_states>.empty());

// ---- a text beside another widget ------------------------------------------------------------

constexpr auto dark_box = crui::group({.size = {40 * px, 40 * px}, .style = {.bg_color = night, .bg_opa = all}});
constexpr auto pale_box = crui::group({.size = {40 * px, 40 * px}, .style = {.bg_color = colour(0xeeeeee), .bg_opa = all}});
constexpr auto clear_box = crui::group({.size = {40 * px, 40 * px}});
constexpr auto dark_text = crui::label({.align = "center", .text = "Berlin", .style = {.text_color = black}});

constexpr auto on_dark_box  = card(white, dark_box, dark_text);
constexpr auto on_pale_box  = card(white, pale_box, dark_text);
constexpr auto on_clear_box = card(white, clear_box, dark_text);
constexpr auto under_it     = card(white, dark_text, dark_box);
static_assert(tells<on_dark_box>("another widget of the same parent may lie under it"));
static_assert(told<on_pale_box>.empty());   // readable on the box too
static_assert(told<on_clear_box>.empty());  // the box draws nothing
static_assert(told<under_it>.empty());      // the box comes later: it covers the text

// Apart by their numbers, in each direction.
constexpr auto placed(int x, int y) { return crui::label({.text = "A", .x = x * px, .y = y * px, .style = {.text_color = black}}); }
constexpr auto right_of_it = card(white, dark_box, placed(40, 0));
constexpr auto below_it    = card(white, dark_box, placed(0, 40));
constexpr auto over_edge   = card(white, dark_box, placed(39, 39));
static_assert(told<right_of_it>.empty());
static_assert(told<below_it>.empty());
static_assert(!told<over_edge>.empty());

// A layout keeps its children apart, but not one that ignores it.
constexpr auto in_a_row = crui::row({.style = {.bg_color = white, .bg_opa = all}}, dark_box, words(black));
constexpr auto out_of_row =
  crui::row({.style = {.bg_color = white, .bg_opa = all}}, dark_box,
            crui::label({.ignore_layout = true, .text = "Berlin", .style = {.text_color = black}}));
static_assert(told<in_a_row>.empty());
static_assert(!told<out_of_row>.empty());

// ---- states ----------------------------------------------------------------------------------

// Two states together that each on its own can be read.
constexpr auto both_states = crui::button(
  {
    .style         = {.bg_color = night, .bg_opa = all, .text_color = white},
    .style_checked = {.text_color = colour(0xffff80)},
    .style_pressed = {.bg_color = colour(0xffffff), .text_color = black},
  },
  crui::label({.text = "Save"})
);
static_assert(told<both_states>.empty());  // pressed ranks above checked, so both of its colours win
constexpr auto half_states = crui::button(
  {
    .style         = {.bg_color = white, .bg_opa = all, .text_color = black},
    .style_checked = {.bg_color = night, .text_color = white},
    .style_pressed = {.bg_color = colour(0xe0e0e0)},
  },
  crui::label({.text = "Save"})
);
static_assert(tells<half_states>("while the button is checked and pressed"));

// A label is checked with the button that hands it the state, and never without it.
constexpr auto checked_with_it = crui::button(
  {.checkable = true, .state_trickle = true, .style = {.bg_color = black}, .style_checked = {.bg_color = white}},
  crui::label({.text = "Save", .style = {.text_color = white}, .style_checked = {.text_color = black}})
);
static_assert(told<checked_with_it>.empty());

// A text that is hidden by the state that darkens its ground is not seen there.
constinit crui::state<bool> on{false};
constexpr auto hidden_then = crui::group(
  {.checked = crui::bind(on), .style = {.bg_color = white, .bg_opa = all}, .style_checked = {.bg_color = black}},
  crui::label({.hidden = crui::bind(on), .text = "Save", .style = {.text_color = black}})
);
static_assert(told<hidden_then>.empty());

// ---- pages -----------------------------------------------------------------------------------

enum class page { home, about };
constinit crui::state<page> current{page::home};
constexpr auto pale_page = crui::group(words(white));
constexpr auto dark_page = crui::group(words(black));
constexpr auto pages     = card(night, crui::shown(current, crui::is<page::home>(pale_page), crui::otherwise()));
constexpr auto one_dark  = card(night, crui::shown(current, crui::is<page::home>(pale_page), crui::is<page::about>(dark_page)));
static_assert(told<pages>.empty());  // white on the night of the card, not on the screen
static_assert(tells<one_dark>("#000000 on #202020"));

// The screens of a navigator are pages too.
constinit crui::navigator nav{page::home};
constexpr auto back        = crui::swipe_from("bottom", 20 * px);
constexpr auto screens     = card(night, crui::shown(nav, {.back = back}, crui::is<page::home>(pale_page), crui::is<page::about>(pale_page)));
constexpr auto dark_screen = card(night, crui::shown(nav, {.back = back}, crui::is<page::home>(pale_page), crui::is<page::about>(dark_page)));
static_assert(told<screens>.empty());
static_assert(tells<dark_screen>("#000000 on #202020"));

// A text over a widget that shows pages lies on any of them.
extern const crui::page far_page;
constexpr auto night_page = card(night, words(white));
constexpr auto light_page = card(colour(0xeeeeee), words(black));
constexpr auto beside_pages(const auto& arm) {
  return card(white, crui::group(crui::shown(current, crui::is<page::home>(arm), crui::otherwise())), dark_text);
}
constexpr auto over_light_page = beside_pages(light_page);
constexpr auto over_night_page = beside_pages(night_page);
constexpr auto over_far_page   = beside_pages(far_page);
static_assert(told<over_light_page>.empty());
static_assert(tells<over_night_page>("another widget of the same parent may lie under it"));
static_assert(tells<over_far_page>("another widget of the same parent may lie under it"));
constinit const crui::page far_page = crui::page_of<light_page>;

// ---- the colours are the ones that LVGL draws --------------------------------------------------

constexpr int side = 200;
constinit crui::frame<side, side> frame;

// Every label here is underlined: the line is drawn in the colour of the text, with no soft edge.
constexpr auto lined(const auto& style) { return crui::label({.text = "Save", .style = crui::style({.text_decor = "underline"}) | style}); }

struct pair {
  int text = 0, ground = 0;
};

int number_after(std::string_view text, std::size_t at) {
  int value = 0;
  constexpr int hexadecimal = 16;
  std::from_chars(text.data() + at + 1, text.data() + text.size(), value, hexadecimal);
  return value;
}
// The pair in the message about `state`: "is pressed".
pair told_pair(std::string_view message, std::string_view state) {
  message.remove_prefix(message.find(state));
  const std::size_t first = message.find('#');
  return {number_after(message, first), number_after(message, message.find('#', first + 1))};
}

// How far two colours are apart in the channel where they differ most.
int apart(int a, int b) {
  constexpr int channel = 255, step = 8;
  int most = 0;
  for (int shift = 0; shift <= 2 * step; shift += step) most = std::max(most, std::abs((a >> shift & channel) - (b >> shift & channel)));
  return most;
}

// LVGL rounds each colour it mixes, a few times on the way to the pixel.
constexpr int rounding = 4;

int pixel(const lv_draw_buf_t* picture, int x, int y) {
  const lv_color32_t c = *static_cast<const lv_color32_t*>(lv_draw_buf_goto_xy(picture, static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y)));
  return c.red << 16 | c.green << 8 | c.blue;
}

lv_obj_t* first_label(lv_obj_t* o) {
  if (lv_obj_check_type(o, &lv_label_class)) return o;
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(o); ++i)
    if (lv_obj_t* found = first_label(lv_obj_get_child(o, static_cast<std::int32_t>(i)))) return found;
  return nullptr;
}

template <const auto& Tree>
void drawn_as_told(crui::application& app, crui::display& display, lv_state_t state, std::string_view words) {
  alignas(crui::mounted<Tree>) std::array<std::byte, sizeof(crui::mounted<Tree>)> room;
  auto* tree = crui::detail::mounted_access::build_page<Tree>(room.data(), display.screen());
  lv_obj_t* const root = tree->root().raw();
  lv_obj_add_state(root, state);
  for (int i = 0; i < 10; ++i) app.advance(50 * ms), app.step();  // LVGL's look changes a colour over time

  static_assert(!told<Tree>.empty());
  const pair expected = told_pair(told<Tree>, words);
  check(told<Tree>.contains(words));
  lv_draw_buf_t* picture = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_XRGB8888);
  check(picture != nullptr);
  lv_area_t area;
  lv_obj_get_coords(first_label(root), &area);
  int nearest = apart(0, 0xffffff);
  for (int y = area.y1; y <= area.y2; ++y)
    for (int x = area.x1; x <= area.x2; ++x) nearest = std::min(nearest, apart(pixel(picture, x, y), expected.text));
  const int ground = pixel(picture, area.x1, area.y1);
  check(nearest <= rounding);
  check(apart(ground, expected.ground) <= rounding);
  if (nearest > rounding || apart(ground, expected.ground) > rounding)
    std::printf("%.*s\n  the nearest pixel is %d away, the ground is #%06x\n", static_cast<int>(told<Tree>.size()), told<Tree>.data(), nearest,
                static_cast<unsigned>(ground));
  lv_draw_buf_destroy(picture);
  std::destroy_at(tree);
}

constexpr auto plain = card(white, lined(crui::style({.text_color = colour(0x999999)})));
constexpr auto see_through = card(white, lined(crui::style({.text_color = black, .text_opa = crui::raw(40 * pct)})));
constexpr auto faded = card(
  white,
  crui::group({.size = {80 * px, 40 * px}, .style = {.bg_color = colour(0x505050), .bg_opa = crui::raw(50 * pct)}}, lined(crui::style({.text_color = grey})))
);
constexpr auto veiled = card(
  black, crui::group({.size = {80 * px, 40 * px}, .style = {.bg_color = white, .bg_opa = all, .opa = crui::raw(50 * pct)}}, lined(crui::style({.text_color = white})))
);
constexpr auto pressed = crui::button({.style = {.bg_color = grey, .text_color = colour(0xc0c0c0)}}, lined(crui::style({})));
constexpr auto pressed_only = crui::button({.style = {.bg_color = black, .text_color = white}, .style_pressed = {.bg_color = colour(0xa0a0a0)}}, lined(crui::style({})));
constexpr auto unshaded     = crui::button(
  {.style = {.bg_color = black, .text_color = white}, .style_pressed = {.bg_color = colour(0xa0a0a0), .recolor_opa = crui::raw(0 * pct)}},
  lined(crui::style({}))
);
constexpr auto checked = crui::button({.style = {.text_color = colour(0xe08080)}, .style_checked = {.text_color = colour(0xe08080)}}, lined(crui::style({})));
constexpr auto trickled = crui::button(
  {.state_trickle = true, .style = {.bg_color = black}},
  crui::label({.text = "Save", .style = {.text_color = white, .text_decor = "underline"}, .style_pressed = {.text_color = colour(0x505050)}})
);
constexpr auto in_boxes = crui::box({.size = {120 * px, 80 * px}}, lined(crui::style({.text_color = colour(0xa0a0a0)})));

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  drawn_as_told<plain>(app, display, LV_STATE_DEFAULT, "cannot be read:"sv);
  drawn_as_told<see_through>(app, display, LV_STATE_DEFAULT, "cannot be read:"sv);
  drawn_as_told<faded>(app, display, LV_STATE_DEFAULT, "cannot be read:"sv);
  drawn_as_told<veiled>(app, display, LV_STATE_DEFAULT, "cannot be read:"sv);
  drawn_as_told<pressed>(app, display, LV_STATE_DEFAULT, "cannot be read:"sv);
  drawn_as_told<pressed_only>(app, display, LV_STATE_PRESSED, "the button is pressed"sv);
  drawn_as_told<unshaded>(app, display, LV_STATE_PRESSED, "the button is pressed"sv);
  drawn_as_told<checked>(app, display, LV_STATE_CHECKED, "the button is checked:"sv);
  drawn_as_told<trickled>(app, display, LV_STATE_PRESSED, "the button is pressed"sv);
  drawn_as_told<in_boxes>(app, display, LV_STATE_DEFAULT, "cannot be read:"sv);

  // The program declares no theme, so its trees are checked on LVGL's own look, and this display has it.
  auto shown = crui::mount<pages>(display.screen());
  check(shown.has_value());
  return failures == 0 ? 0 : 1;
}
