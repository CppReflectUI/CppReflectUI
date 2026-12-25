// A position, a size and a style value of one number follow a state: x, y, width and height
// through a state of a length, and a value of a widget's own style (a scale, an offset, an
// opacity) through a state of what the value holds. Each test reads what LVGL has after a change.

#include <crui/crui.hpp>

#include "check.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>

namespace {

using namespace crui::units;

constinit crui::frame<200, 100> frame;

static_assert(crui::state_value<crui::length>);

// ---- a state of a length -----------------------------------------------------------

void a_state_holds_a_length() {
  crui::state<crui::length> wide{10 * px};
  static_assert(std::same_as<decltype(wide.get()), crui::length>);
  check(wide.get() == 10 * px);
  // A value the compiler cannot fold.
  const volatile int to = 35;
  wide = to * px;
  check(wide.get() == 35 * px && wide.get() != 10 * px);
  // A percentage and "as the content needs" are lengths too, and come back as they went in.
  wide = 50 * pct;
  check(wide.get() == crui::length{50 * pct} && wide.get() != 50 * px);
  wide = crui::size_content;
  check(wide.get() == crui::size_content);
  // The subject for C code carries LVGL's coordinate.
  wide = 7 * px;
  check(lv_subject_get_int(wide.raw()) == 7);
  lv_subject_set_int(wide.raw(), 9);
  check(wide.get() == 9 * px);
}

// ---- x, y, width and height --------------------------------------------------------

constinit crui::state left{10 * px};
constinit crui::state top{20 * px};
constinit crui::state wide{30 * px};
constinit crui::state tall{40 * px};

constexpr auto placed = crui::group(
  {.size = {200 * px, 100 * px}},
  crui::group({
    .id     = "box",
    .height = crui::bind(tall),
    .width  = crui::bind(wide),
    .x      = crui::bind(left),
    .y      = crui::bind(top),
  })
);

void a_position_and_a_size_follow_a_state(crui::display& display) {
  auto root = crui::mount<placed>(display.screen());
  if (!root) return check(false);
  lv_obj_t* box = root->get<"box">().raw();
  lv_obj_update_layout(box);
  check(lv_obj_get_x(box) == 10 && lv_obj_get_y(box) == 20);
  check(lv_obj_get_width(box) == 30 && lv_obj_get_height(box) == 40);

  const volatile int by = 5;
  left = (10 + by) * px;
  top  = (20 + by) * px;
  wide = (30 + by) * px;
  tall = (40 + by) * px;
  lv_obj_update_layout(box);
  check(lv_obj_get_x(box) == 15 && lv_obj_get_y(box) == 25);
  check(lv_obj_get_width(box) == 35 && lv_obj_get_height(box) == 45);

  // A percentage is of the parent, which is 200 px wide and 100 px tall.
  wide = 50 * pct;
  tall = 25 * pct;
  lv_obj_update_layout(box);
  check(lv_obj_get_width(box) == 100 && lv_obj_get_height(box) == 25);
  left = 10 * px, top = 20 * px, wide = 30 * px, tall = 40 * px;
}

// A computed that returns a length is followed as a state is: one state moves two widgets.
constinit crui::state step{crui::counter{2}};
constexpr int pitch = 12;
template <int Column>
constinit crui::computed column_x{[](crui::counter s) { return (Column + s.value) * pitch * px; }, step};

constexpr auto columns = crui::group(
  {.size = {200 * px, 100 * px}},
  crui::group({.id = "first", .x = crui::bind(column_x<0>)}),
  crui::group({.id = "second", .x = crui::bind(column_x<1>)})
);

void a_position_follows_a_computed(crui::display& display) {
  auto root = crui::mount<columns>(display.screen());
  if (!root) return check(false);
  lv_obj_t* first  = root->get<"first">().raw();
  lv_obj_t* second = root->get<"second">().raw();
  lv_obj_update_layout(first);
  check(lv_obj_get_x(first) == 24 && lv_obj_get_x(second) == 36);
  const volatile int to = 5;
  step = crui::counter{to};
  lv_obj_update_layout(first);
  check(lv_obj_get_x(first) == 60 && lv_obj_get_x(second) == 72);
  step = crui::counter{2};
}

// ---- a value of a style ------------------------------------------------------------

constexpr int full_size = 256;  // LVGL's scale of a widget drawn as large as it is

constinit crui::state zoom{crui::counter{full_size}};
constinit crui::state aside{4 * px};
constinit crui::state seen{crui::percent{100}};
constinit crui::state filled{crui::percent{50}};
constinit crui::state<lv_color_t> ground{lv_color_t{.blue = 0x10, .green = 0x20, .red = 0x30}};

constexpr auto styled = crui::group(
  {.size = {200 * px, 100 * px}},
  crui::bar({
    .id    = "bar",
    .style = crui::style({
      .bg_color        = crui::bind(ground),
      .opa             = crui::bind(seen),
      .radius          = crui::raw(3 * px),
      .transform_scale = crui::bind(zoom),
      .translate_x     = crui::bind(aside),
    }),
    .style_indicator = crui::style({.opa = crui::bind(filled)}),
  })
);

void a_style_value_follows_a_state(crui::display& display) {
  auto root = crui::mount<styled>(display.screen());
  if (!root) return check(false);
  lv_obj_t* bar = root->get<"bar">().raw();
  check(lv_obj_get_style_transform_scale_x(bar, LV_PART_MAIN) == full_size);
  check(lv_obj_get_style_transform_scale_y(bar, LV_PART_MAIN) == full_size);
  check(lv_obj_get_style_translate_x(bar, LV_PART_MAIN) == 4);
  check(lv_obj_get_style_opa(bar, LV_PART_MAIN) == LV_OPA_COVER);
  // A colour follows a state of a colour.
  check(lv_color_eq(lv_obj_get_style_bg_color(bar, LV_PART_MAIN), lv_color_make(0x30, 0x20, 0x10)));
  // The value beside them in the same style is a constant, and stays.
  check(lv_obj_get_style_radius(bar, LV_PART_MAIN) == 3);
  // A style of a part follows its own state, and leaves the main part alone.
  check(lv_obj_get_style_opa(bar, LV_PART_INDICATOR) == 127);

  const volatile int half = full_size / 2;
  zoom   = crui::counter{half};
  aside  = -6 * px;
  seen   = crui::percent{0};
  filled = crui::percent{100};
  ground = lv_color_make(0x01, 0x02, 0x03);
  check(lv_color_eq(lv_obj_get_style_bg_color(bar, LV_PART_MAIN), lv_color_make(0x01, 0x02, 0x03)));
  check(lv_obj_get_style_transform_scale_x(bar, LV_PART_MAIN) == full_size / 2);
  check(lv_obj_get_style_transform_scale_y(bar, LV_PART_MAIN) == full_size / 2);
  check(lv_obj_get_style_translate_x(bar, LV_PART_MAIN) == -6);
  check(lv_obj_get_style_opa(bar, LV_PART_MAIN) == LV_OPA_TRANSP);
  check(lv_obj_get_style_opa(bar, LV_PART_INDICATOR) == LV_OPA_COVER);
  check(lv_obj_get_style_radius(bar, LV_PART_MAIN) == 3);
  zoom = crui::counter{full_size}, aside = 4 * px, seen = crui::percent{100}, filled = crui::percent{50};
}

// ---- a shorthand, and a value LVGL names ---------------------------------------------

constinit crui::state inset{4 * px};
constinit crui::state narrow{6 * px};
constinit crui::state<lv_text_align_t> side{LV_TEXT_ALIGN_CENTER};

// The long form that the style sets itself wins over a shorthand that follows a state, and the
// narrower shorthand over the wider one, as among constants.
constexpr auto spelled = crui::label({
  .id    = "text",
  .text  = "a",
  .style = crui::style({
    .pad_all    = crui::bind(inset),
    .pad_hor    = crui::bind(narrow),
    .pad_left   = crui::raw(2 * px),
    .text_align = crui::bind(side),
  }),
});

void a_bound_shorthand_follows_as_its_long_forms(crui::display& display) {
  auto root = crui::mount<spelled>(display.screen());
  if (!root) return check(false);
  lv_obj_t* text = root->get<"text">().raw();
  check(lv_obj_get_style_pad_top(text, LV_PART_MAIN) == 4);
  check(lv_obj_get_style_pad_bottom(text, LV_PART_MAIN) == 4);
  check(lv_obj_get_style_pad_right(text, LV_PART_MAIN) == 6);
  check(lv_obj_get_style_pad_left(text, LV_PART_MAIN) == 2);
  check(lv_obj_get_style_text_align(text, LV_PART_MAIN) == LV_TEXT_ALIGN_CENTER);

  // Whichever state changes last, each side keeps the one it follows.
  narrow = 9 * px;
  inset  = 12 * px;
  side   = LV_TEXT_ALIGN_RIGHT;
  check(lv_obj_get_style_pad_top(text, LV_PART_MAIN) == 12);
  check(lv_obj_get_style_pad_bottom(text, LV_PART_MAIN) == 12);
  check(lv_obj_get_style_pad_right(text, LV_PART_MAIN) == 9);
  check(lv_obj_get_style_pad_left(text, LV_PART_MAIN) == 2);
  check(lv_obj_get_style_text_align(text, LV_PART_MAIN) == LV_TEXT_ALIGN_RIGHT);
  // And in the other order: the wider one first, then the narrower.
  inset  = 4 * px;
  narrow = 6 * px;
  side   = LV_TEXT_ALIGN_CENTER;
  check(lv_obj_get_style_pad_top(text, LV_PART_MAIN) == 4);
  check(lv_obj_get_style_pad_right(text, LV_PART_MAIN) == 6);
  check(lv_obj_get_style_pad_left(text, LV_PART_MAIN) == 2);
}

// ---- a state that is a variable template --------------------------------------------

// One state for each of several widgets is a variable template. Under a sanitizer GCC 16.2 does
// not compare its address with null in a constant expression, so a style asks what a value
// follows, never where it is bound: this case must compile with the sanitizers' flags.
template <int At>
constinit crui::state zoom_of{crui::counter{256 + At}};

template <int At>
constexpr auto zoomed = crui::button({
  .id    = "tile",
  .style = crui::style({.transform_scale = crui::bind(zoom_of<At>), .translate_x = crui::raw(At * px)}) |
           crui::touch_unchecked<"a test of its style">,
});

void a_style_value_follows_a_state_of_a_variable_template(crui::display& display) {
  auto root = crui::mount<zoomed<2>>(display.screen());
  if (!root) return check(false);
  lv_obj_t* tile = root->get<"tile">().raw();
  check(lv_obj_get_style_transform_scale_x(tile, LV_PART_MAIN) == 258);
  check(lv_obj_get_style_translate_x(tile, LV_PART_MAIN) == 2);
  const volatile int smaller = 128;
  zoom_of<2> = crui::counter{smaller};
  check(lv_obj_get_style_transform_scale_x(tile, LV_PART_MAIN) == 128);
  check(lv_obj_get_style_transform_scale_y(tile, LV_PART_MAIN) == 128);
  zoom_of<2> = crui::counter{258};
}

// ---- the watcher ends with its widget ----------------------------------------------

std::size_t heap_used() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.total_size - m.free_size;
}

void a_deleted_widget_follows_nothing(crui::display& display) {
  // Once, so that what LVGL makes for its own on the first tree is not counted.
  { auto root = crui::mount<styled>(display.screen()); }
  const std::size_t before = heap_used();
  {
    auto root = crui::mount<styled>(display.screen());
    if (!root) return check(false);
    check(heap_used() > before);
  }
  check(heap_used() == before);
  // The state has no watcher left: a change reaches no widget that is gone.
  zoom = crui::counter{full_size / 4};
  zoom = crui::counter{full_size};
  auto again = crui::mount<styled>(display.screen());
  if (!again) return check(false);
  check(lv_obj_get_style_transform_scale_x(again->get<"bar">().raw(), LV_PART_MAIN) == full_size);
}

// A widget with four properties that follow states keeps one handler in LVGL for all of them:
// each handler is a block of LVGL's heap, and LVGL walks them at every event of the widget. The
// four watchers are a chain behind it, and all end with the widget.
void a_widget_keeps_one_handler_for_its_watchers(crui::display& display) {
  { auto root = crui::mount<placed>(display.screen()); }
  const std::size_t before = heap_used();
  {
    auto root = crui::mount<placed>(display.screen());
    if (!root) return check(false);
    lv_obj_t* box = root->get<"box">().raw();
    int handlers = 0;
    for (std::uint32_t i = 0; i < lv_obj_get_event_count(box); ++i)
      handlers += lv_event_dsc_get_cb(lv_obj_get_event_dsc(box, i)) == &crui::detail::drop_nodes;
    check(handlers == 1);
    int watchers = 0;
    for (auto* n = crui::detail::first_node_of(box); n != nullptr; n = n->next_of_widget) {
      check(n->widget == box);
      ++watchers;
    }
    check(watchers == 4);
    // Each of them still follows its state.
    const volatile int by = 7;
    left = (10 + by) * px, top = (20 + by) * px, wide = (30 + by) * px, tall = (40 + by) * px;
    lv_obj_update_layout(box);
    check(lv_obj_get_x(box) == 17 && lv_obj_get_y(box) == 27);
    check(lv_obj_get_width(box) == 37 && lv_obj_get_height(box) == 47);
  }
  check(heap_used() == before);
  // No state has a watcher left: a change reaches no widget that is gone.
  left = 10 * px, top = 20 * px, wide = 30 * px, tall = 40 * px;
  check(crui::detail::first_node_of(display.screen().raw()) == nullptr);
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  a_state_holds_a_length();
  a_position_and_a_size_follow_a_state(display);
  a_position_follows_a_computed(display);
  a_style_value_follows_a_state(display);
  a_bound_shorthand_follows_as_its_long_forms(display);
  a_style_value_follows_a_state_of_a_variable_template(display);
  a_deleted_widget_follows_nothing(display);
  a_widget_keeps_one_handler_for_its_watchers(display);
  return failures == 0 ? 0 : 1;
}
