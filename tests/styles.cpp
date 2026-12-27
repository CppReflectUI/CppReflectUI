#include <crui/crui.hpp>

#include "check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <span>
#include <type_traits>

// This file turns the token rule off, to test styles on their own and the setting itself.
template <>
inline constexpr crui::config crui::cfg<crui::override>{.rules = {.raw_style_values = true}};

namespace {

using namespace crui::units;

// ---- the words for the compiler among the layers ---------------------------------------------------

struct read_as {
  lv_style_selector_t selector;
  bool contrast, glyphs, statement;
};
constexpr bool is_read_as(const read_as& r) {
  return crui::detail::states_contrast(r.selector) == r.contrast && crui::detail::states_glyphs(r.selector) == r.glyphs &&
         crui::detail::is_statement(r.selector) == r.statement;
}
constexpr lv_style_selector_t last_part_and_state = static_cast<lv_style_selector_t>(LV_PART_ANY) | static_cast<lv_style_selector_t>(LV_STATE_ANY);
static_assert(is_read_as({crui::detail::text_ground_selector, true, false, true}));
static_assert(is_read_as({crui::detail::contrast_unchecked_selector, true, false, true}));
static_assert(is_read_as({crui::detail::touch_unchecked_selector, false, false, true}));
static_assert(is_read_as({crui::detail::font_holds_selector, false, true, true}));
static_assert(is_read_as({crui::detail::glyphs_unchecked_selector, false, true, true}));
static_assert(is_read_as({last_part_and_state, false, false, false}));

// A crui::on of one state may hold a text_ground alone: the ground of the text in that state.
struct ground_case {
  lv_style_selector_t selector;
  std::size_t layers;
  lv_style_selector_t first;
  bool sets;
  bool is_ground;
};
consteval bool judged_as(const ground_case& c) {
  const std::array<crui::detail::style_layer, 2> list{crui::detail::style_layer{c.first, nullptr}, crui::detail::style_layer{c.first, nullptr}};
  crui::detail::style_t<void> s{};
  s.layers = crui::detail::style_layers(std::span(list).first(c.layers));
  if (c.sets) s.radius = crui::raw(1 * crui::units::px);
  return crui::detail::is_ground_of_a_state<void>(c.selector, s) == c.is_ground;
}
constexpr lv_style_selector_t ground = crui::detail::text_ground_selector;
constexpr lv_style_selector_t checked = LV_STATE_CHECKED;
static_assert(judged_as({.selector = checked, .layers = 1, .first = ground, .sets = false, .is_ground = true}));
static_assert(judged_as({.selector = LV_STATE_DEFAULT, .layers = 1, .first = ground, .sets = false, .is_ground = false}));  // no state
static_assert(judged_as({.selector = static_cast<lv_style_selector_t>(LV_PART_INDICATOR) | checked, .layers = 1, .first = ground, .sets = false, .is_ground = false}));  // a part
static_assert(judged_as({.selector = checked, .layers = 0, .first = ground, .sets = false, .is_ground = false}));
static_assert(judged_as({.selector = checked, .layers = 2, .first = ground, .sets = false, .is_ground = false}));
static_assert(judged_as({.selector = checked, .layers = 1, .first = crui::detail::contrast_unchecked_selector, .sets = false, .is_ground = false}));
static_assert(judged_as({.selector = checked, .layers = 1, .first = ground + 1, .sets = false, .is_ground = false}));
static_assert(judged_as({.selector = checked, .layers = 1, .first = ground, .sets = true, .is_ground = false}));

// The layer of that crui::on holds the state beside the words.
consteval bool ground_of_the_state() {
  crui::detail::style_t<void> words{};
  const std::array list{crui::detail::style_layer{ground, nullptr}};
  words.layers = crui::detail::style_layers(std::define_static_array(list));
  const auto out = crui::detail::layer_of<void>(checked, words);
  return out.layers.count == 1 && out.layers.first->selector == (ground | checked);
}
static_assert(ground_of_the_state());

// A named style, reused by two nodes.
constexpr auto card = crui::style(
    {.bg_color = crui::rgb(0x1b2430), .bg_opa = 100 * pct, .border_width = 0 * px, .pad_all = 12 * px,
     .radius = 8 * px});

constexpr auto ui = crui::column(
    {.flex_align = {LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER},
     .size = {320 * px, 240 * px},
     .style = {.bg_color = crui::rgb(0x0d1117), .bg_opa = 100 * pct, .radius = 0 * px}})[
    crui::column({.id = "card", .size = {200 * px, crui::size_content}, .style = card})[
        crui::label({.id = "title", .text = "Speed", .style = {.text_color = crui::rgb(0xe6edf3)}}),
        crui::label({.id = "unit", .text = "km/h",
                   .style = {.text_color = crui::rgb(0xb1bac4), .text_opa = 80 * pct}})],
    crui::box({.id = "plain", .size = {40 * px, 10 * px}})];

constinit crui::state offset{4 * px};
constinit crui::state opacity{crui::percent{50}};
constexpr auto followed = crui::box(
    {.style = crui::style({.opa = crui::bind(opacity), .translate_x = crui::bind(offset)})});

void follows_with_plain_styles(crui::obj screen) {
  auto root = crui::mount<followed>(screen);
  if (!root) return check(false);
  check(root->root().get<"style_opa">(LV_PART_MAIN) == 127);
  check(root->root().get<"style_translate_x">(LV_PART_MAIN) == 4);
  opacity = crui::percent{100};
  offset = 8 * px;
  check(root->root().get<"style_opa">(LV_PART_MAIN) == LV_OPA_COVER);
  check(root->root().get<"style_translate_x">(LV_PART_MAIN) == 8);
}

// The types of a few style members.
using style_type = std::remove_cvref_t<decltype(card)>;
static_assert(std::is_same_v<decltype(style_type{}.radius), crui::arg<crui::styled<crui::length>>>);
static_assert(std::is_same_v<decltype(style_type{}.bg_opa), crui::arg<crui::styled<crui::opa>>>);
static_assert(std::is_same_v<decltype(style_type{}.bg_color), crui::arg<crui::styled<lv_color_t>>>);
// Enums are structure, not design: they stay plain.
static_assert(std::is_same_v<decltype(style_type{}.text_align), crui::arg<lv_text_align_t>>);
static_assert(std::is_same_v<decltype(style_type{}.transform_scale_x),
                             crui::arg<crui::styled<crui::strict<std::int32_t>>>>);
// A style's rotation is in tenths of a degree: LVGL's doc comment says so.
static_assert(std::is_same_v<decltype(style_type{}.transform_rotation),
                             crui::arg<crui::styled<crui::decidegrees>>>);

// card sets five properties; pad_all has no LV_STYLE_* id, so four go to the const style.
struct card_style {
  static constexpr const auto& get() { return card; }
};
static_assert(crui::detail::const_count<card_style> == 4);
static_assert(crui::detail::const_props<card_style>().back().prop == LV_STYLE_PROP_INV);

bool same(lv_color_t a, lv_color_t b) {
  return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

std::size_t free_bytes() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.free_size;
}

void applies(crui::obj screen) {
  auto root = crui::mount<ui>(screen);
  check(root.has_value());
  if (!root) return;

  auto c = root->get<"card">();
  check(same(c.get<"style_bg_color">(LV_PART_MAIN), crui::rgb(0x1b2430)));
  check(c.get<"style_radius">(LV_PART_MAIN) == 8);
  check(c.get<"style_border_width">(LV_PART_MAIN) == 0);
  check(c.get<"style_pad_top">(LV_PART_MAIN) == 12);  // from pad_all, spelled out into the constant style
  check(c.get<"style_bg_opa">(LV_PART_MAIN) == LV_OPA_COVER);

  check(same(root->get<"title">().get<"style_text_color">(LV_PART_MAIN), crui::rgb(0xe6edf3)));
  check(root->get<"unit">().get<"style_text_opa">(LV_PART_MAIN) == 204);

  // Changing a style at run time uses local styles and wins over the const one.
  c.set({.style = crui::style({.radius = 2 * px})});
  check(c.get<"style_radius">(LV_PART_MAIN) == 2);
}

// A node whose style is all const must not cost more heap than one with no style,
// apart from LVGL's entry that points to the style.
void const_styles_use_no_heap_for_values(crui::obj screen) {
  static constexpr auto bare = crui::box();
  static constexpr auto styled = crui::box(
      {.style = {.bg_color = crui::rgb(0x112233), .bg_opa = 100 * pct, .border_color = crui::rgb(0x445566),
                 .border_width = 2 * px, .outline_width = 1 * px, .radius = 4 * px,
                 .shadow_width = 3 * px, .text_color = crui::rgb(0x778899)}});
  static constexpr auto shorthand = crui::box({.style = {.pad_all = 4 * px}});

  auto cost = [&](auto mount) {
    const auto before = free_bytes();
    auto m = mount();
    return before - free_bytes();
  };
  const auto bare_cost = cost([&] { return crui::mount<bare>(screen); });
  const auto styled_cost = cost([&] { return crui::mount<styled>(screen); });
  const auto shorthand_cost = cost([&] { return crui::mount<shorthand>(screen); });

  // Eight const properties cost one small style entry. A shorthand is spelled out into its four
  // long forms, which are const too: no local style.
  check(styled_cost - bare_cost <= 32);
  check(shorthand_cost - bare_cost <= 32);
}

// Styles merged at run time, not folded by the compiler.
void merges_at_run_time(crui::obj screen) {
  auto base = crui::style({.bg_color = crui::rgb(0x101010), .radius = 4 * px});
  auto over = crui::style({.radius = 9 * px, .text_color = crui::rgb(0x202020)});
  const auto merged = base | over;
  auto box = screen.add<"obj">().set({.style = merged});
  check(box.get<"style_radius">(LV_PART_MAIN) == 9);  // the right side wins
  check(same(box.get<"style_bg_color">(LV_PART_MAIN), crui::rgb(0x101010)));
  check(same(box.get<"style_text_color">(LV_PART_MAIN), crui::rgb(0x202020)));
  lv_obj_delete(box.raw());
}

// Two nodes whose styles have the same values share one constant style, and a node with
// other values has its own: one object for each distinct style, not for each node.
constexpr auto three = crui::column()[
    crui::label({.style = {.text_color = crui::rgb(0x102030)}}),
    crui::label({.style = {.text_color = crui::rgb(0x102030)}}),
    crui::label({.style = {.text_color = crui::rgb(0x203040)}})];

consteval std::size_t style_member() {
  for (std::size_t i = 0; i < crui::detail::members_of_kept<"label">.size(); ++i)
    if (std::meta::identifier_of(crui::detail::members_of_kept<"label">[i]) == "style") return i;
  return 0;
}

template <std::size_t Child>
constexpr const lv_style_t* style_of_child = crui::detail::shared_const_style<crui::detail::style_at<three, style_member(), Child>>();

static_assert(style_of_child<0> == style_of_child<1>);
// Not a comparison of the two addresses: a sanitizer build does not take that as a constant.
constexpr std::uint8_t first_red(const lv_style_t* s) {
  return static_cast<const lv_style_const_prop_t*>(s->values_and_props)[0].value.color.red;
}
static_assert(first_red(style_of_child<0>) == 0x10 && first_red(style_of_child<2>) == 0x20);

void renders(const char* reference) {
  auto root = crui::mount<ui>(crui::screen_active());
  check(lv_test_screenshot_compare(reference) == LV_TEST_SCREENSHOT_RESULT_PASSED);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    std::printf("usage: styles <reference.png>\n");
    return 2;
  }
  lv_init();
  lv_test_display_create(320, 240);
  auto screen = crui::screen_active();

  applies(screen);
  follows_with_plain_styles(screen);
  const_styles_use_no_heap_for_values(screen);
  merges_at_run_time(screen);
  renders(argv[1]);

  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
