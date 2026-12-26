// The rule that what a finger presses is large enough (crui/detail/touch_size.hpp): which widgets it asks, where it
// takes a size from, and that the least size it works out is never more than the touch area that LVGL gives the widget.
#include <crui/crui.hpp>
#include <crui/list.hpp>
#include <crui/look.hpp>
#include <crui/mode_look.hpp>
#include <crui/shown.hpp>
#include <crui/signal.hpp>
#include <crui/theme.hpp>

#include "check.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <string_view>
#include <type_traits>
#include <utility>

// ---- programs of other kinds -------------------------------------------------------------------

struct dense_panel;
struct in_signal;
struct in_two_themes;
struct low_theme_first;
struct in_one_large_theme;
struct large_when_pressed;
struct no_panel;

constexpr char design_json[] = R"({
  "size": {"target": {"$type": "dimension", "$value": {"value": 60, "unit": "px"}},
           "key": {"$type": "dimension", "$value": {"value": 40, "unit": "px"}}},
  "corner": {"radius": {"$type": "dimension", "$value": "{size.key}"}},
  "wide": {"width": {"$type": "dimension", "$value": "{size.target}"}, "height": {"$type": "dimension", "$value": "{size.target}"},
           "pressed": {"height": {"$type": "dimension", "$value": "{size.key}"}}},
  "low": {"width": {"$type": "dimension", "$value": "{size.target}"}, "height": {"$type": "dimension", "$value": "{size.key}"}}
})";
constexpr char small_json[] = R"({
  "size": {"target": {"$type": "dimension", "$value": {"value": 60, "unit": "px"}},
           "key": {"$type": "dimension", "$value": {"value": 40, "unit": "px"}}},
  "corner": {"radius": {"$type": "dimension", "$value": "{size.key}"}},
  "wide": {"width": {"$type": "dimension", "$value": "{size.target}"}, "height": {"$type": "dimension", "$value": "{size.key}"},
           "pressed": {"height": {"$type": "dimension", "$value": "{size.key}"}}}
})";
constexpr auto tok = crui::tokens<design_json>;
constexpr auto small_tok = crui::tokens<small_json>;

struct first_design;
struct small_design;
struct both;

template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};
template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<first_design>{.tokens = tok};
template <>
inline constexpr crui::design_of<decltype(small_tok)> crui::design<small_design>{.tokens = small_tok};
template <>
inline constexpr crui::mode_designs_of<first_design> crui::mode_designs<crui::override>{};
template <>
inline constexpr crui::mode_designs_of<first_design, small_design> crui::mode_designs<both>{};

constexpr crui::theme_styles large_buttons =
  crui::theme({.button = {.style = {.min_height = tok.size.target, .min_width = tok.size.target}}});
constexpr crui::theme_styles low_buttons =
  crui::theme({.button = {.style = {.min_height = tok.size.key, .min_width = tok.size.target}}});
constexpr crui::theme_styles large_pressed_buttons =
  crui::theme({.button = {.style_pressed = {.min_height = tok.size.target, .min_width = tok.size.target}}});

template <>
inline constexpr auto crui::touch_target<dense_panel> = tok.size.target;
template <>
inline constexpr auto crui::display_themes<in_signal> = crui::themes_of<crui::signal::dark>;
template <>
inline constexpr auto crui::display_themes<in_two_themes> = crui::themes_of<large_buttons, low_buttons>;
template <>
inline constexpr auto crui::display_themes<low_theme_first> = crui::themes_of<low_buttons, large_buttons>;
template <>
inline constexpr auto crui::display_themes<in_one_large_theme> = crui::themes_of<large_buttons>;
template <>
inline constexpr auto crui::display_themes<large_when_pressed> = crui::themes_of<large_pressed_buttons>;
template <>
inline constexpr crui::config crui::cfg<no_panel>{.rules = {.small_touch_targets = true}};

namespace {

using namespace crui::units;
namespace touch = crui::detail::touch;

template <const auto& Tree, class Program = crui::override>
constexpr std::string_view told = touch::too_small<Tree, Program>;
template <const auto& Tree, class Program = crui::override>
constexpr bool passes = told<Tree, Program>.empty();

// Not std::string_view::contains: see tests/contrast_told.hpp.
template <const auto& Tree, class Program = crui::override>
consteval bool tells(std::string_view part) {
  const std::string_view all = told<Tree, Program>;
  for (std::size_t from = 0; from + part.size() <= all.size(); ++from) {
    std::size_t same = 0;
    while (same < part.size() && all[from + same] == part[same]) ++same;
    if (same == part.size()) return true;
  }
  return false;
}

void pressed() {}

// ---- the limit -----------------------------------------------------------------------------------

constexpr auto key(int width, int height) { return crui::box({.id = "key", .size = {width * px, height * px}, .on_clicked = &pressed}); }

constexpr auto just_enough = key(48, 48);
constexpr auto too_narrow  = key(47, 48);
constexpr auto too_low     = key(48, 47);
constexpr auto too_small   = key(20, 10);
static_assert(passes<just_enough>);
static_assert(tells<too_narrow>("the obj 'key' is too small for a finger: its width is 47 px."));
static_assert(tells<too_low>("the obj 'key' is too small for a finger: its height is 47 px."));
static_assert(tells<too_small>("its width is 20 px and its height is 10 px."));
static_assert(tells<too_small>("at least 48 by 48 px"));

// A program with a denser panel asks for more, and one with none for nothing.
constexpr auto dense_enough = key(60, 60);
static_assert(tells<just_enough, dense_panel>("at least 60 by 60 px"));
static_assert(passes<dense_enough, dense_panel>);
static_assert(passes<too_small, no_panel>);

// ---- who takes a press ---------------------------------------------------------------------------

constexpr crui::length ten = 10 * px;

constexpr auto a_label     = crui::label({.size = {ten, ten}, .text = "a"});
constexpr auto still_box   = crui::box({.size = {ten, ten}});
constexpr auto still_slide = crui::slider({.clickable = false, .size = {ten, ten}});
constexpr auto quiet       = crui::box({.size = {ten, ten}, .on_swiped = [](crui::swipe) {}, .on_turned = [](crui::counter) {}});
static_assert(passes<a_label> && passes<still_box> && passes<still_slide> && passes<quiet>);

constexpr auto clicked   = crui::label({.size = {ten, ten}, .text = "a", .on_clicked = &pressed});
constexpr auto short_one = crui::box({.size = {ten, ten}, .on_short_clicked = &pressed});
constexpr auto one       = crui::box({.size = {ten, ten}, .on_single_clicked = &pressed});
constexpr auto two       = crui::box({.size = {ten, ten}, .on_double_clicked = &pressed});
constexpr auto three     = crui::box({.size = {ten, ten}, .on_triple_clicked = &pressed});
constexpr auto held      = crui::box({.size = {ten, ten}, .on_long_pressed = &pressed});
constexpr auto held_on   = crui::box({.size = {ten, ten}, .on_long_pressed_repeat = &pressed});
constexpr auto down      = crui::box({.size = {ten, ten}, .on_pressed = &pressed});
constexpr auto moved     = crui::box({.size = {ten, ten}, .on_pressing = &pressed});
constexpr auto up        = crui::box({.size = {ten, ten}, .on_released = &pressed});
constexpr auto checkable = crui::box({.checkable = true, .size = {ten, ten}});
static_assert(!passes<clicked> && !passes<short_one> && !passes<one> && !passes<two> && !passes<three> && !passes<held>);
static_assert(!passes<held_on> && !passes<down> && !passes<moved> && !passes<up> && !passes<checkable>);

constexpr auto button   = crui::button({.size = {ten, ten}});
constexpr auto slider   = crui::slider({.size = {ten, ten}});
constexpr auto toggle   = crui::toggle({.size = {ten, ten}});
constexpr auto checkbox = crui::checkbox({.size = {ten, ten}});
constexpr auto dropdown = crui::dropdown({.size = {ten, ten}});
constexpr auto roller   = crui::roller({.size = {ten, ten}});
constexpr auto textarea = crui::textarea({.size = {ten, ten}});
constexpr auto spinbox  = crui::widget<"spinbox">({.size = {ten, ten}});
constexpr auto arc      = crui::arc({.size = {ten, ten}});
static_assert(!passes<button> && !passes<slider> && !passes<toggle> && !passes<checkbox> && !passes<dropdown>);
static_assert(!passes<roller> && !passes<textarea> && !passes<spinbox> && !passes<arc>);

// A clickable that follows a state may be true.
constinit crui::state<bool> open{false};
constexpr auto maybe = crui::button({.clickable = crui::bind(open), .size = {ten, ten}});
static_assert(!passes<maybe>);

// ---- where the size comes from --------------------------------------------------------------------

constexpr auto raw48 = crui::raw(48 * px);
constexpr auto raw30 = crui::raw(30 * px);

constexpr auto by_itself      = crui::button(crui::label({.text = "Save"}));
constexpr auto by_width       = crui::button({.height = 48 * px, .width = 48 * px});
constexpr auto by_style       = crui::button({.style = {.height = raw48, .width = raw48}});
constexpr auto by_style_size  = crui::button({.style = {.size = {crui::raw(48), crui::raw(48)}}});
constexpr auto by_least       = crui::button({.style = {.min_height = raw48, .min_width = raw48}});
constexpr auto by_layer       = crui::button({.style = crui::on("default", {.min_height = raw48, .min_width = raw48})});
constexpr auto by_state_only  = crui::button({.style_pressed = {.min_height = raw48, .min_width = raw48}});
constexpr auto by_look        = crui::button({.style = crui::look<"wide">});
constexpr auto by_low_look    = crui::button({.style = crui::look<"low">});
constexpr auto own_beats_look = crui::button({.height = 48 * px, .style = crui::look<"low">});
constexpr auto own_too_low    = crui::button({.height = 30 * px, .style = crui::look<"wide">});
static_assert(tells<by_itself>("cannot tell whether the button 'Save' is large enough for a finger"));
static_assert(tells<by_itself>("its width and its height depend on what it holds"));
static_assert(passes<by_width> && passes<by_style> && passes<by_style_size> && passes<by_least> && passes<by_layer>);
static_assert(!passes<by_state_only>);
static_assert(passes<by_look> && !passes<by_low_look> && passes<own_beats_look>);
static_assert(tells<own_too_low>("its height is 30 px."));

// A least size wins over a size, and a largest one makes a widget small.
constexpr auto least_wins = crui::button({.size = {ten, ten}, .style = {.min_height = raw48, .min_width = raw48}});
constexpr auto most_wins  = crui::button({.size = {99 * px, 99 * px}, .style = {.max_height = raw30}});
constexpr auto least_over_most =
  crui::button({.size = {99 * px, 99 * px}, .style = {.max_height = raw30, .min_height = raw48}});
constexpr auto most_of_content = crui::button({.style = {.max_height = raw30, .pad_all = raw30}});
static_assert(passes<least_wins>);
static_assert(tells<most_wins>("its height is 30 px."));
static_assert(passes<least_over_most>);
static_assert(tells<most_of_content>("its height is 30 px."));

// What a widget holds adds to its padding and its border, which are a least size. The narrow shorthand wins.
constexpr auto by_padding = crui::button({.style = {.pad_all = crui::raw(24 * px)}});
constexpr auto by_border  = crui::button({.style = {.border_width = crui::raw(4 * px), .pad_all = crui::raw(20 * px)}});
constexpr auto short_pad  = crui::button({.style = {.pad_all = crui::raw(24 * px), .pad_ver = crui::raw(20 * px)}});
static_assert(passes<by_padding> && passes<by_border>);
static_assert(tells<short_pad>("its height depends on what it holds"));

// The finger may press beyond the widget.
constexpr auto reached   = crui::button({.ext_click_area = 24});
constexpr auto too_short = crui::toggle({.ext_click_area = 8});
constexpr auto toggled   = crui::toggle({.ext_click_area = 9});
static_assert(passes<reached> && passes<toggled>);
static_assert(tells<too_short>("its height is 30 px, with 8 px around it that take the finger too"));

// A theme and a mode look, each in every one of its modes.
static_assert(passes<by_itself, in_signal>);  // Signal's button is as high as its target, and pads its text
static_assert(tells<by_itself, in_two_themes>("its height depends on what it holds"));
constexpr auto in_modes = crui::button({.look = crui::mode_look<"wide", both>});
constexpr auto in_large = crui::button({.look = crui::mode_look<"wide">});
static_assert(tells<in_modes>("its height is 40 px."));
static_assert(passes<in_large>);
// Each mode is checked with its own theme, and a mode without one with the last.
static_assert(tells<by_itself, low_theme_first>("its height depends on what it holds"));
constexpr auto cornered = crui::button({.look = crui::mode_look<"corner", both>});
static_assert(passes<cornered, in_one_large_theme>);
// A mode look with fewer modes than the program has themes leaves no theme out.
constexpr auto cornered_once = crui::button({.look = crui::mode_look<"corner">});
static_assert(tells<cornered_once, in_two_themes>("its height depends on what it holds"));
// What a theme gives a widget only while it is pressed is not its size.
static_assert(tells<by_itself, large_when_pressed>("its width and its height depend on what it holds"));

// ---- a part of the parent ------------------------------------------------------------------------

constexpr auto whole = crui::button({.size = {100 * pct, 100 * pct}});
constexpr auto half  = crui::button({.size = {50 * pct, 48 * px}});
constexpr auto page  = crui::group({.on_clicked = &pressed});
static_assert(passes<whole>);  // of the screen
static_assert(tells<half>("its width is a part of the screen's"));
static_assert(passes<page>);

constexpr auto in_box     = [](int width, auto child) { return crui::group({.size = {width * px, 60 * px}}, child); };
constexpr auto half_of_96 = in_box(96, half);
constexpr auto half_of_94 = in_box(94, half);
constexpr auto of_content = crui::group({.size = {crui::size_content, crui::size_content}}, half);
constexpr auto padded     = crui::group({.size = {100 * px, 60 * px}, .style = {.pad_hor = crui::raw(4 * px)}}, half);
static_assert(passes<half_of_96>);
static_assert(tells<half_of_94>("its width is a part of its parent's"));
static_assert(tells<of_content>("its width is a part of its parent's"));
static_assert(!passes<padded>);  // half of 92

// What a row has left.
constexpr auto grown       = crui::button({.flex_grow = 1, .height = 48 * px});
constexpr auto in_a_row    = crui::row({.size = {300 * px, 60 * px}}, grown);
constexpr auto in_a_column = crui::column({.size = {300 * px, 300 * px}}, crui::button({.flex_grow = 1, .width = 48 * px}));
constexpr auto grown_least =
  crui::row({.size = {300 * px, 60 * px}}, crui::button({.flex_grow = 1, .height = 48 * px, .style = {.min_width = raw48}}));
static_assert(tells<in_a_row>("its width is what a row or a column has left (.flex_grow)"));
static_assert(tells<in_a_column>("its height is what a row or a column has left (.flex_grow)"));
static_assert(passes<grown_least>);

constinit crui::state<crui::length> size_now{60 * px};
constexpr auto follows = crui::button({.height = crui::bind(size_now), .width = 60 * px});
static_assert(tells<follows>("its height follows a state"));

// ---- a reason ------------------------------------------------------------------------------------

constexpr auto excused  = crui::box({.size = {ten, ten}, .style = crui::touch_unchecked<"a test">, .on_clicked = &pressed});
constexpr auto excusing = crui::group({.style = crui::touch_unchecked<"a test">}, too_small);
constexpr auto beside   = crui::group(excused, too_small);
static_assert(passes<excused> && passes<excusing> && !passes<beside>);
// It says nothing about the text.
constexpr auto faint = crui::label({.text = "a", .style = crui::style({.text_color = crui::raw(crui::rgb(0xeeeeee))}) | crui::touch_unchecked<"a test">});
static_assert(!crui::detail::contrast::unreadable<faint>.empty());

// ---- lists and pages -------------------------------------------------------------------------------

struct track_id {
  int value;
};
struct track {
  track_id id;
  const char* title;
};
constinit crui::list<track, 4> tracks;
constexpr auto playlist = crui::group(crui::each(tracks, &track::id, crui::button({.size = {100 * px, 40 * px}}, crui::label({.text = crui::bind(&track::title)}))));
static_assert(tells<playlist>("the button is too small for a finger: its height is 40 px."));

enum class screen { home, about };
constinit crui::state<screen> current{screen::home};
constexpr auto pages  = crui::group(crui::shown(current, crui::is<screen::home>(just_enough), crui::is<screen::about>(too_low)));
constexpr auto a_when = crui::group(crui::when(open, too_low));
static_assert(tells<pages>("its height is 47 px."));
static_assert(tells<a_when>("its height is 47 px."));

// Each widget that is too small has a line of its own.
constexpr auto two_unlike = crui::group(too_narrow, too_low);
static_assert(tells<two_unlike>("its width is 47 px.") && tells<two_unlike>("its height is 47 px."));

// Two alike are one line of the message.
constexpr auto twice = crui::group(too_low, too_low);
static_assert(told<twice>.size() == told<too_low>.size());

// ---- what LVGL does ---------------------------------------------------------------------------------

// The least touch area that the rule counts on for the only child of `Tree`, or for `Tree` when it has none.
struct least {
  int width;
  int height;
};
template <const auto& Tree>
consteval least least_of() {
  touch::findings f{.target = touch::target_px<crui::override>};
  using looks = crui::detail::contrast::looks_of<crui::detail::contrast::program_themes<crui::override>>;
  const auto of = [&](const auto& n, const touch::room& in) {
    const touch::measure m = touch::measure_of<looks, std::remove_cvref_t<decltype(n)>::kind>(f, n.p, n.how);
    return std::pair{m, touch::box_of(m, in)};
  };
  const auto [outer, frame] = of(Tree, {});
  const auto [inner, child] = of(Tree.kids.k0, touch::room_in(outer, frame));
  return {child.width.least + 2 * touch::or_none(inner.reach), child.height.least + 2 * touch::or_none(inner.reach)};
}

enum class agrees { exactly, at_least };

// The touch area of the first child of the built tree is the one the rule worked out, or larger. Built through the door
// that crui::shown uses, because crui::mount refuses a tree with a small widget.
template <const auto& Tree>
void compare(crui::display& display, agrees how) {
  alignas(crui::mounted<Tree>) std::array<std::byte, sizeof(crui::mounted<Tree>)> memory;
  auto* tree = crui::detail::mounted_access::build_page<Tree>(memory.data(), display.screen());
  check(tree != nullptr && *tree);
  lv_obj_update_layout(display.screen().raw());
  lv_area_t area{};
  lv_obj_get_click_area(lv_obj_get_child(lv_obj_get_child(display.screen().raw(), 0), 0), &area);
  constexpr least counted = least_of<Tree>();
  const int width = lv_area_get_width(&area), height = lv_area_get_height(&area);
  const bool ok = how == agrees::exactly ? width == counted.width && height == counted.height
                                         : width >= counted.width && height >= counted.height;
  if (!ok) std::printf("LVGL %d x %d, the rule %d x %d\n", width, height, counted.width, counted.height);
  check(ok);
  std::destroy_at(tree);
}

// Each kind with the size that its class gives it.
constexpr auto lvgl_slider   = crui::group(crui::slider());
constexpr auto lvgl_switch   = crui::group(crui::toggle());
constexpr auto lvgl_arc      = crui::group(crui::arc());
constexpr auto lvgl_textarea = crui::group(crui::textarea());
constexpr auto lvgl_box      = crui::group(crui::box());
constexpr auto lvgl_button   = crui::group(crui::button());
constexpr auto lvgl_checkbox = crui::group(crui::checkbox());
constexpr auto lvgl_dropdown = crui::group(crui::dropdown());
constexpr auto lvgl_roller   = crui::group(crui::roller());
constexpr auto lvgl_spinbox  = crui::group(crui::widget<"spinbox">());
constexpr auto one_line      = crui::group(crui::textarea({.height = 90 * px, .one_line = true}));
constexpr auto one_line_size = crui::group(crui::textarea({.one_line = true, .size = {90 * px, 90 * px}}));

void what_lvgl_gives_a_kind(crui::display& display) {
  compare<lvgl_slider>(display, agrees::exactly);
  compare<lvgl_switch>(display, agrees::exactly);
  compare<lvgl_arc>(display, agrees::exactly);
  compare<lvgl_textarea>(display, agrees::exactly);
  compare<lvgl_box>(display, agrees::exactly);
  compare<lvgl_button>(display, agrees::at_least);
  compare<lvgl_checkbox>(display, agrees::at_least);
  compare<lvgl_dropdown>(display, agrees::at_least);
  compare<lvgl_roller>(display, agrees::at_least);
  compare<lvgl_spinbox>(display, agrees::at_least);
  compare<one_line>(display, agrees::at_least);
  compare<one_line_size>(display, agrees::exactly);
}

// Each way to say a size.
constexpr auto look_in_group  = crui::group(by_look);
constexpr auto low_in_group   = crui::group(own_too_low);
constexpr auto size_in_group  = crui::group(by_style_size);
constexpr auto least_in_group = crui::group(least_wins);
constexpr auto over_in_group  = crui::group(least_over_most);
constexpr auto most_in_group  = crui::group(most_wins);
constexpr auto pads_in_group  = crui::group(by_border);
constexpr auto cut_in_group   = crui::group(most_of_content);
constexpr auto reach_in_group = crui::group(reached);
constexpr auto content_size   = crui::group(crui::button({.content_height = 60 * px, .content_width = 60 * px}));
constexpr auto both_ways      = crui::group(crui::button({.height = 90 * px, .size = {60 * px, 60 * px}, .width = 70 * px}));

void what_a_program_says(crui::display& display) {
  compare<look_in_group>(display, agrees::exactly);
  compare<low_in_group>(display, agrees::exactly);
  compare<size_in_group>(display, agrees::exactly);
  compare<least_in_group>(display, agrees::exactly);
  compare<over_in_group>(display, agrees::exactly);
  compare<most_in_group>(display, agrees::exactly);
  compare<pads_in_group>(display, agrees::exactly);
  compare<cut_in_group>(display, agrees::at_least);
  compare<reach_in_group>(display, agrees::at_least);
  compare<content_size>(display, agrees::at_least);
  compare<both_ways>(display, agrees::exactly);
}

// A part of a parent, whose padding and border LVGL's own theme gives, and what a row has left.
constexpr auto part_of_a_box = crui::box({.size = {200 * px, 150 * px}}, crui::button({.size = {100 * pct, 50 * pct}}));
constexpr auto least_part    = crui::group({.size = {200 * px, 150 * px}}, crui::button({.style = {.min_width = crui::raw(50 * pct)}}));
constexpr auto most_part     = crui::group({.size = {200 * px, 150 * px}}, crui::button({.size = {200 * px, 50 * px}, .style = {.max_width = crui::raw(50 * pct)}}));

void what_a_parent_leaves(crui::display& display) {
  compare<half_of_96>(display, agrees::exactly);
  compare<padded>(display, agrees::exactly);
  compare<part_of_a_box>(display, agrees::at_least);
  compare<least_part>(display, agrees::at_least);
  compare<most_part>(display, agrees::exactly);
  compare<in_a_row>(display, agrees::at_least);
  compare<in_a_column>(display, agrees::at_least);
  compare<grown_least>(display, agrees::at_least);
}

constinit crui::frame<320, 240> small_frame;
constinit crui::frame<800, 480> large_frame;  // LVGL's theme pads more on a large screen

}  // namespace

int main() {
  crui::application app;
  crui::display small_one{app, small_frame};
  what_lvgl_gives_a_kind(small_one);
  what_a_program_says(small_one);
  what_a_parent_leaves(small_one);
  crui::display large_one{app, large_frame};
  what_lvgl_gives_a_kind(large_one);
  what_a_parent_leaves(large_one);
  return failures == 0 ? 0 : 1;
}
