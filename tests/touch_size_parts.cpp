// The parts of the rule that a finger can hit what it presses (crui/detail/touch_size.hpp), each with the values at
// its edges. It all runs in the compiler; tests/touch_size.cpp asks the rule about whole trees.
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>
#include <crui/theme.hpp>

#include <string_view>

constexpr char parts_json[] = R"({"corner": {"radius": {"$type": "dimension", "$value": {"value": 8, "unit": "px"}}}})";
constexpr auto parts_tok = crui::tokens<parts_json>;
struct parts_design;
struct parts_modes;
template <>
inline constexpr crui::design_of<decltype(parts_tok)> crui::design<parts_design>{.tokens = parts_tok};
template <>
inline constexpr crui::mode_designs_of<parts_design, parts_design> crui::mode_designs<parts_modes>{};

namespace {

namespace touch = crui::detail::touch;
using touch::doubt;
using touch::far;
using touch::moving;
using touch::none;
using touch::unset;

consteval bool is(const touch::side& s, int least, doubt why = doubt::sure) { return s.least == least && s.why == why; }
// No property gives a number below `unset`: the parts take any int, and only `unset` and `moving` mean something else.
constexpr int below = unset - 1;

// ---- a length of LVGL's ----------------------------------------------------------------

static_assert(is(touch::length_of(unset, far, 5), 0, doubt::state));
static_assert(is(touch::length_of(moving, far, 5), 0, doubt::state));
static_assert(is(touch::length_of(LV_SIZE_CONTENT, far, 5), 5, doubt::content));
static_assert(is(touch::length_of(40, none, 5), 40));
static_assert(is(touch::length_of(LV_PCT(100), none, 5), 0, doubt::parent));
static_assert(is(touch::length_of(LV_PCT(100), far, 5), far));
static_assert(is(touch::length_of(LV_PCT(150), far, 5), far));
static_assert(is(touch::length_of(LV_PCT(99), far, 5), 0, doubt::screen));
static_assert(is(touch::length_of(LV_PCT(50), 90, 5), 45, doubt::parent));
static_assert(is(touch::length_of(below, far, 5), 0, doubt::screen));
static_assert(is(touch::length_of(LV_PCT(100), -1, 5), 0, doubt::parent));  // a room of -1 pixels is not known
static_assert(is(touch::length_of(LV_PCT(50), -4, 5), -2, doubt::parent));  // one below that is a number like any other
// A side longer than `far` is still a number of pixels, not the screen.
static_assert(is(touch::length_of(LV_PCT(1), far + 100, 5), (far + 100) / 100, doubt::parent));

static_assert(touch::or_none(unset) == 0 && touch::or_none(moving) == 0 && touch::or_none(-3) == -3);
static_assert(touch::or_lvgl(unset, 7) == 7 && touch::or_lvgl(-3, 7) == -3);
static_assert(touch::or_none(below) == below && touch::or_lvgl(below, 7) == below);

// ---- a side ----------------------------------------------------------------------------

consteval touch::along sized(int size, int least = unset, int most = unset, int before = unset, int after = unset) {
  return {.size = size, .least = least, .most = most, .before = before, .after = after};
}

// What a widget holds is at least its padding and its border, and never less than none.
static_assert(is(touch::side_of(sized(LV_SIZE_CONTENT, unset, unset, 3, 4), 2, far, false), 11, doubt::content));
static_assert(is(touch::side_of(sized(LV_SIZE_CONTENT, unset, unset, -4), unset, far, false), 0, doubt::content));
static_assert(is(touch::side_of(sized(60), unset, far, true), 0, doubt::grown));

// A largest size cuts a side that is longer, and says so only when it is not known itself.
static_assert(is(touch::side_of(sized(40, unset, 90), unset, far, false), 40));
static_assert(is(touch::side_of(sized(90, unset, 40), unset, far, false), 40));
static_assert(is(touch::side_of(sized(40, unset, LV_PCT(50)), unset, 80, false), 40));
static_assert(is(touch::side_of(sized(90, unset, LV_PCT(50)), unset, 80, false), 40, doubt::limited));
static_assert(is(touch::side_of(sized(90, unset, LV_SIZE_CONTENT), unset, far, false), 0, doubt::limited));
static_assert(is(touch::side_of(sized(90, unset, moving), unset, far, false), 0, doubt::limited));

// A least size lengthens a side that is shorter.
static_assert(is(touch::side_of(sized(40, 90), unset, far, false), 90));
static_assert(is(touch::side_of(sized(90, 40), unset, far, false), 90));
static_assert(is(touch::side_of(sized(LV_SIZE_CONTENT, LV_SIZE_CONTENT), unset, far, false), 0, doubt::content));
static_assert(is(touch::side_of(sized(-5), unset, far, false), -5));
// A limit below `unset` is a limit: here a part of the screen's.
static_assert(is(touch::side_of(sized(60, unset, below), unset, far, false), 0, doubt::limited));
static_assert(is(touch::side_of(sized(-5, below), unset, far, false), 0));

// ---- what is inside ----------------------------------------------------------------------

static_assert(touch::is_known({5}) && touch::is_known({-5}) && touch::is_known({5, doubt::grown}));
static_assert(touch::is_known({5, doubt::screen}) && touch::is_known({5, doubt::parent}) && touch::is_known({5, doubt::limited}));
static_assert(!touch::is_known({5, doubt::content}) && !touch::is_known({5, doubt::state}) && !touch::is_known({0}));

static_assert(!touch::moves(sized(0), 0) && !touch::moves(sized(0, 0, 0, unset, unset), unset));
static_assert(touch::moves(sized(0, 0, 0, moving, 0), 0) && touch::moves(sized(0, 0, 0, 0, moving), 0));
static_assert(touch::moves(sized(0, 0, 0, 0, 0), moving));

static_assert(touch::inside_of(sized(0, unset, unset, 1, 2), 3, {100}) == 91);
static_assert(touch::inside_of(sized(0), unset, {100}) == 100 - 2 * touch::lvgl_pad - 2 * touch::lvgl_border);
static_assert(touch::inside_of(sized(0, unset, unset, 30, 30), 0, {50}) == 0);
static_assert(touch::inside_of(sized(0, unset, unset, 1, 2), 3, {far}) == far);
static_assert(touch::inside_of(sized(0, unset, unset, 1, 2), 3, {far + 100}) == far + 91);
static_assert(touch::inside_of(sized(0, unset, unset, 0, 0), 0, {100, doubt::content}) == none);
static_assert(touch::inside_of(sized(0, unset, unset, moving, 0), 0, {100}) == none);

// ---- a widget in a row or a column -------------------------------------------------------

consteval touch::box boxed(int grow, int flow) {
  return touch::box_of({.width = 60, .height = 60, .grow = grow}, {.flow = flow});
}
static_assert(is(boxed(1, LV_FLEX_FLOW_ROW).width, 0, doubt::grown) && is(boxed(1, LV_FLEX_FLOW_ROW).height, 60));
static_assert(is(boxed(1, LV_FLEX_FLOW_COLUMN).height, 0, doubt::grown) && is(boxed(1, LV_FLEX_FLOW_COLUMN).width, 60));
static_assert(is(boxed(1, unset).width, 60) && is(boxed(0, LV_FLEX_FLOW_ROW).width, 60));
static_assert(is(boxed(unset, LV_FLEX_FLOW_ROW).width, 60));
static_assert(is(boxed(moving, LV_FLEX_FLOW_ROW).width, 0, doubt::grown));  // a grow that follows a state
static_assert(is(boxed(below, LV_FLEX_FLOW_ROW).width, 0, doubt::grown));
static_assert(is(boxed(1, below).height, 0, doubt::grown));  // an odd flow is a column's

// A layout without a flow is a row; a flow that follows a state is taken as one.
consteval int flow_in(int flow, int layout) {
  return touch::room_in({.flow = flow, .layout = layout}, touch::box_of({}, {})).flow;
}
static_assert(flow_in(unset, LV_LAYOUT_FLEX) == LV_FLEX_FLOW_ROW);
static_assert(flow_in(unset, 0) == unset && flow_in(unset, unset) == unset && flow_in(unset, moving) == unset);
static_assert(flow_in(LV_FLEX_FLOW_COLUMN, LV_LAYOUT_FLEX) == LV_FLEX_FLOW_COLUMN);
static_assert(flow_in(moving, unset) == LV_FLEX_FLOW_ROW);
static_assert(flow_in(below, LV_LAYOUT_FLEX) == below);

// ---- what a factory starts with ------------------------------------------------------------

consteval touch::measure started(crui::detail::start how) {
  touch::measure m;
  touch::put_start(m, how);
  return m;
}
constexpr touch::measure group = started(crui::detail::start::group);
static_assert(group.width == LV_PCT(100) && group.height == LV_PCT(100));
static_assert(group.left == 0 && group.right == 0 && group.top == 0 && group.bottom == 0 && group.border == 0 && group.reach == 0);
static_assert(group.flow == unset && started(crui::detail::start::plain).flow == unset);
static_assert(started(crui::detail::start::row).width == unset && started(crui::detail::start::column).width == unset);
static_assert(started(crui::detail::start::row).flow == 0 && started(crui::detail::start::column).flow == 1);
// A way to start that is none of the four says nothing about the flow.
static_assert(started(static_cast<crui::detail::start>(4)).flow == unset);

// ---- a mode look -----------------------------------------------------------------------------

constexpr crui::theme_styles tall = crui::theme({.button = {.style = {.min_height = crui::raw(48 * crui::px)}}});
constexpr const lv_style_t* tall_style = crui::detail::theme_access::entries(tall)->style;

// Only the entries of the main part count, wherever they stand in the table.
constexpr crui::detail::mode_entry main_last[] = {{tall_style, LV_STATE_PRESSED}, {tall_style, LV_PART_MAIN}};
constexpr crui::detail::mode_object main_last_look{.entries = main_last, .modes = 1, .per = 2};
struct looked {
  struct {
    bool set;
    struct {
      crui::detail::mode_look_ref v0;
    } v;
  } look;
};
consteval int height_from(const crui::detail::mode_object& object) {
  touch::measure m;
  touch::findings f;
  touch::put_look(m, f, looked{.look = {.set = true, .v = {{&object}}}});
  return m.min_height;
}
static_assert(height_from(main_last_look) == 48);

// The kind "screen" takes what a theme gives the screen, here nothing: the end of the theme is not one of its styles.
static_assert(touch::measure_of_kind<"screen", crui::detail::with_theme<tall>>.min_height == unset);

// A widget that takes no press and holds none is not measured, so its mode look adds no mode to the walk.
constexpr auto tinted = crui::label({.text = "a", .look = crui::mode_look<"corner", parts_modes>});
consteval std::size_t modes_after_tinted() {
  touch::findings f{.modes = 0};
  touch::walk<crui::detail::contrast::looks_of<crui::detail::theme_list<>>>(f, tinted, {});
  return f.modes;
}
static_assert(modes_after_tinted() == 0);

// ---- what is found ---------------------------------------------------------------------------

consteval touch::finding found(std::string_view kind = "k", std::string_view id = "i", const char* words = "w",
                               int width = 20, int height = 20, int reach = 2) {
  return {.kind = kind, .id = id, .words = words, .width = {width}, .height = {height}, .reach = reach};
}
consteval bool differs(const touch::finding& other) { return !found().reads_as(other) && !other.reads_as(found()); }
static_assert(found().reads_as(found()));
static_assert(differs(found("l")) && differs(found("k", "j")) && differs(found("k", "i", "x")));
static_assert(differs(found("k", "i", "w", 21)) && differs(found("k", "i", "w", 20, 21)));
static_assert(differs(found("k", "i", "w", 20, 20, 3)));

// The list keeps `most` findings, each once, and drops what comes after them.
consteval int kept_of(int added) {
  touch::finding bad[touch::findings::most]{};
  touch::findings f{.bad = bad};
  for (int i = 0; i < added; ++i) {
    touch::add(f, found("k", "i", "w", i));
    touch::add(f, found("k", "i", "w", i));
  }
  return f.count;
}
static_assert(kept_of(2) == 2 && kept_of(touch::findings::most + 2) == touch::findings::most);
// A list that says it holds more than `most` takes nothing more.
consteval int kept_when_over() {
  touch::finding bad[touch::findings::most + 2]{};
  touch::findings f{.bad = bad, .count = touch::findings::most + 1};
  touch::add(f, found());
  return f.count;
}
static_assert(kept_when_over() == touch::findings::most + 1);

// A walk of its own starts at the first theme, with one mode.
static_assert(touch::findings{}.target == 0 && touch::findings{}.mode == 0 && touch::findings{}.modes == 1);

// ---- the names of a widget -------------------------------------------------------------------

constexpr auto saves = crui::button(crui::label({.text = "Save"}), crui::label({.text = "Other"}));
constexpr auto ticked = crui::button(crui::label({.text = LV_SYMBOL_OK}), crui::label({.text = "Other"}));
static_assert(std::string_view(touch::words_in(saves)) == "Save");
static_assert(std::string_view(touch::words_in(ticked)) == LV_SYMBOL_OK);

static_assert(touch::named(found("button", "", "Save")) == "the button 'Save'");
static_assert(touch::named(found("button", "", "")) == "the button");
static_assert(touch::named(found("button", "", LV_SYMBOL_OK)) == "the button that shows an icon");

// ---- the words of the message ------------------------------------------------------------------

static_assert(touch::pixels(-3) == "0 px" && touch::pixels(0) == "0 px" && touch::pixels(1) == "1 px");

static_assert(touch::about("width", touch::side{5}) == "its width is 5 px");
static_assert(touch::about("width", touch::side{5, doubt::state}) == "its width follows a state");

consteval touch::finding with_sides(touch::side width, touch::side height, int reach = 0) {
  return {.kind = "button", .id = "", .words = "", .width = width, .height = height, .reach = reach};
}
constexpr std::string_view both_hold = "its width and its height depend on what it holds";
static_assert(touch::about_both(with_sides({0, doubt::content}, {0, doubt::content})) == both_hold);
static_assert(touch::about_both(with_sides({9}, {0, doubt::content})) == "its width is 9 px and its height depends on what it holds");
static_assert(touch::about_both(with_sides({0, doubt::content}, {9})) == "its width depends on what it holds and its height is 9 px");
static_assert(touch::about_both(with_sides({0, doubt::state}, {0, doubt::content})) ==
              "its width follows a state and its height depends on what it holds");
static_assert(touch::about_both(with_sides({0, doubt::content}, {0, doubt::state})) ==
              "its width depends on what it holds and its height follows a state");

constexpr touch::finding nine = with_sides({9}, {7});
static_assert(touch::sides_of(nine, 1, 1) == "its width is 9 px and its height is 7 px");
static_assert(touch::sides_of(nine, 5, 0) == "its width is 9 px" && touch::sides_of(nine, 5, -3) == "its width is 9 px");
static_assert(touch::sides_of(nine, 0, 5) == "its height is 7 px" && touch::sides_of(nine, -3, 5) == "its height is 7 px");

static_assert(touch::is_sure(touch::side{5}, 1) && !touch::is_sure(touch::side{5}, 0) && !touch::is_sure(touch::side{5}, -1));
static_assert(!touch::is_sure(touch::side{5, doubt::content}, 1));
static_assert(!touch::is_sure(touch::side{5, static_cast<doubt>(-1)}, 1));  // only `sure` is sure

// What reaches around the widget counts on both sides of it.
static_assert(touch::message(with_sides({40}, {30}, 4), 48) ==
              "crui: the button is too small for a finger: its height is 30 px, with 4 px around it that take the finger too. "
              "What a finger presses is at least 48 by 48 px (crui::touch_target). Give it a larger .size, or let the finger "
              "press around it: .ext_click_area = 9. If it must stay so, say why: .style = ... | "
              "crui::touch_unchecked<\"sixteen keys share a small face\">.");
static_assert(touch::message(with_sides({30}, {40}, 4), 48) ==
              "crui: the button is too small for a finger: its width is 30 px, with 4 px around it that take the finger too. "
              "What a finger presses is at least 48 by 48 px (crui::touch_target). Give it a larger .size, or let the finger "
              "press around it: .ext_click_area = 9. If it must stay so, say why: .style = ... | "
              "crui::touch_unchecked<\"sixteen keys share a small face\">.");

}  // namespace
