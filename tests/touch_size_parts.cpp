// The parts of the rule that a finger can hit what it presses (crui/detail/touch_size.hpp), each with the values at
// its edges. It all runs in the compiler; tests/touch_size.cpp asks the rule about whole trees.
#include <crui/crui.hpp>

#include <string_view>

namespace {

namespace touch = crui::detail::touch;
using touch::doubt;
using touch::far;
using touch::moving;
using touch::none;
using touch::unset;

consteval bool is(const touch::side& s, int least, doubt why = doubt::sure) { return s.least == least && s.why == why; }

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
// A side longer than `far` is still a number of pixels, not the screen.
static_assert(is(touch::length_of(LV_PCT(1), far + 100, 5), (far + 100) / 100, doubt::parent));

static_assert(touch::or_none(unset) == 0 && touch::or_none(moving) == 0 && touch::or_none(-3) == -3);
static_assert(touch::or_lvgl(unset, 7) == 7 && touch::or_lvgl(-3, 7) == -3);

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

// A layout without a flow is a row; a flow that follows a state is taken as one.
consteval int flow_in(int flow, int layout) {
  return touch::room_in({.flow = flow, .layout = layout}, touch::box_of({}, {})).flow;
}
static_assert(flow_in(unset, LV_LAYOUT_FLEX) == LV_FLEX_FLOW_ROW);
static_assert(flow_in(unset, 0) == unset && flow_in(unset, unset) == unset && flow_in(unset, moving) == unset);
static_assert(flow_in(LV_FLEX_FLOW_COLUMN, LV_LAYOUT_FLEX) == LV_FLEX_FLOW_COLUMN);
static_assert(flow_in(moving, unset) == LV_FLEX_FLOW_ROW);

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
