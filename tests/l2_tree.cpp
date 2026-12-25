#include <crui/crui.hpp>

#include "check.hpp"

#include <cstring>
#include <type_traits>

namespace {

using namespace crui::units;

int resets = 0;
void reset() { ++resets; }

// The slice screen: a title, a dial and a reset button, in a column.
constexpr auto ui = crui::column(
    {.flex_align = {LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER},
     .size = {320 * px, 240 * px}})[
    crui::label({.id = "title", .text = "Speed"}),
    crui::arc({.id = "speedo", .range = {0, 240}, .size = {110 * px, 110 * px}, .value = 120}),
    crui::button({.id = "reset", .ext_click_area = 24, .on_clicked = &reset})[crui::label({.text = "Reset"})]];

// A setter that takes a va_list, or any number of values, is no property, whatever
// type va_list is on the machine.
template <class P>
concept has_text = requires(P p) { p.text; };
template <class P>
concept has_text_vfmt = requires(P p) { p.text_vfmt; };
template <class P>
concept has_text_fmt = requires(P p) { p.text_fmt; };
static_assert(has_text<crui::props<"label">> && !has_text_vfmt<crui::props<"label">> && !has_text_fmt<crui::props<"label">>);

static_assert(crui::detail::id_count<ui> == 3);

// The typed values a props struct accepts.
static_assert(std::is_same_v<decltype(crui::props<"obj">{}.width), crui::arg<crui::horizontal>>);
static_assert(std::is_same_v<decltype(crui::props<"obj">{}.size), crui::arg<crui::horizontal, crui::vertical>>);
static_assert(std::is_same_v<decltype(crui::props<"arc">{}.rotation), crui::arg<crui::angle>>);
static_assert(std::is_same_v<decltype(crui::props<"arc">{}.value), crui::arg<crui::strict<std::int32_t>>>);
static_assert(std::is_same_v<decltype(crui::props<"label">{}.text), crui::arg<const char*>>);
static_assert(std::is_same_v<decltype(crui::props<"label">{}.on_clicked), crui::arg<crui::handler>>);
static_assert(crui::length{50 * pct}.raw() == LV_PCT(50));

// Units are a number times a unit. Kinds: a plain length goes anywhere, a named
// horizontal length goes where a width or x is expected.
static_assert((2 * sec) == (2000 * ms) && (90 * deg).degrees == 90);
constexpr crui::horizontal wide{100 * px};
constexpr auto kinds = crui::box({.width = wide, .x = wide, .y = 5 * px});
static_assert(kinds.p.width.v.v0 == 100);
static_assert(crui::opa{50 * pct}.raw() == 127);
static_assert((crui::rgb(0x3366ff)).red == 0x33 && (crui::rgb(0x3366ff)).blue == 0xff);

void builds_and_names(crui::obj screen) {
  auto root = crui::mount<ui>(screen);
  check(root.has_value());
  if (!root) return;

  auto title = root->get<"title">();
  auto speedo = root->get<"speedo">();
  static_assert(std::is_same_v<decltype(title), crui::view<"label">>);
  static_assert(std::is_same_v<decltype(speedo), crui::view<"arc">>);

  check(std::strcmp(title.get<"text">(), "Speed") == 0);
  check(speedo.get<"value">() == 120);
  check(speedo.get<"max_value">() == 240);
  check(lv_obj_get_child_count(root->root().raw()) == 3);
  check(root->root().get<"style_flex_flow">(LV_PART_MAIN) == LV_FLEX_FLOW_COLUMN);

  resets = 0;
  lv_obj_send_event(root->get<"reset">().raw(), LV_EVENT_CLICKED, nullptr);
  check(resets == 1);

  speedo.set({.value = 60});
  check(speedo.get<"value">() == 60);
}

void owns_its_widgets(crui::obj screen) {
  const auto before = lv_obj_get_child_count(screen.raw());
  {
    auto root = crui::mount<ui>(screen);
    check(lv_obj_get_child_count(screen.raw()) == before + 1);
    check(root->get<"speedo">().get<"value">() == 120);
  }
  check(lv_obj_get_child_count(screen.raw()) == before);
  // It stays where it was built: the widgets and the states it follows point into it.
  static_assert(!std::is_move_constructible_v<crui::mounted<ui>> && !std::is_copy_constructible_v<crui::mounted<ui>>);

  // The parent deletes first: nothing is deleted twice.
  {
    auto box = screen.add<"obj">();
    auto root = crui::mount<ui>(box);
    lv_obj_delete(box.raw());
    check(!root && !root.root());  // not mounted any more
  }
  check(lv_obj_get_child_count(screen.raw()) == before);
}

void renders(crui::obj screen, const char* reference) {
  auto root = crui::mount<ui>(screen);
  check(lv_test_screenshot_compare(reference) == LV_TEST_SCREENSHOT_RESULT_PASSED);

  // The comparison must notice a change.
  root->get<"speedo">().set({.value = 0});
  check(lv_test_screenshot_compare(reference) != LV_TEST_SCREENSHOT_RESULT_PASSED);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    std::printf("usage: l2_tree <reference.png>\n");
    return 2;
  }
  lv_init();
  lv_test_display_create(320, 240);
  auto screen = crui::screen_active();

  builds_and_names(screen);
  owns_its_widgets(screen);
  renders(screen, argv[1]);

  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
