// crui::shown on a display that was given room for pictures and whose panel shows pictures by itself: while its
// pages slide, the panel gets a picture of each page and where it stands, and nothing that LVGL draws.

#include <crui/crui.hpp>
#include <crui/navigator.hpp>
#include <crui/shown.hpp>

#include "check.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace crui::units;

constexpr std::int32_t width = 200;
constexpr std::int32_t height = 100;
constexpr int slide_ms = 200;
constexpr int step_ms = 10;
// A switch waits for the next refresh and LVGL moves an animation once in each of its periods, so a slide ends
// later than its time: twice the time is past it.
constexpr int steps_past_a_slide = 2 * slide_ms / step_ms;
constexpr int steps_into_a_slide = slide_ms / step_ms / 2;

enum class step { one, two, faded, above };
constinit crui::state<step> current{step::one};

constexpr lv_color_t red{.blue = 40, .green = 40, .red = 220};
constexpr lv_color_t green{.blue = 40, .green = 200, .red = 40};

template <const lv_color_t& Color>
constexpr auto page_of_color(const char* text) {
  return crui::column({.size = {width * px, height * px}, .style = {.bg_color = crui::raw(Color), .bg_opa = crui::raw(crui::opa::cover)}},
                      crui::label({.text = text, .style = crui::contrast_unchecked<"the pictures tell the pages apart by these colors">}));
}
constexpr auto page_one = page_of_color<red>("one");
constexpr auto page_two = page_of_color<green>("two");
constexpr auto page_faded = page_of_color<green>("faded");
constexpr auto page_above = page_of_color<green>("above");

constexpr auto from_right = crui::transition({.x = {width * px, 0 * px}}, slide_ms * ms);
constexpr auto to_left = crui::transition({.x = {0 * px, -width * px}}, slide_ms * ms);
constexpr auto from_left = crui::transition({.x = {-width * px, 0 * px}}, slide_ms * ms);
constexpr auto to_right = crui::transition({.x = {0 * px, width * px}}, slide_ms * ms);
constexpr auto fade_in = crui::transition({.opa = {0 * pct, 100 * pct}}, slide_ms * ms);
constexpr auto from_above = crui::transition({.y = {-height * px, 0 * px}}, slide_ms * ms);

constexpr auto pages = crui::group(
    {.size = {width * px, height * px}},
    crui::shown(current, {.enter = from_right, .leave = to_left, .enter_back = from_left, .leave_back = to_right},
                crui::is<step::one>(page_one), crui::is<step::two>(page_two), crui::is<step::faded>(page_faded, {.enter = fade_in}),
                crui::is<step::above>(page_above, {.enter = from_above})));

// The same pages as one screen of a navigator, whose strip for the way back lies beside them.
enum class place { home, other };
constinit crui::navigator where{place::home};
constexpr auto page_other = page_of_color<red>("other");
constexpr auto to_below = crui::transition({.y = {0 * px, height * px}}, slide_ms * ms);
constexpr auto journey = crui::group(
    {.size = {width * px, height * px}},
    crui::shown(where,
                {.back = crui::swipe_from("bottom", 10 * px),
                 .enter = from_above,
                 .leave = to_below,
                 .on_back_at_home = [] {}},  // so the strip stays on the home screen too
                crui::is<place::home>(pages), crui::is<place::other>(page_other)));

// What the panel was given: each screen of pictures, and how many pieces LVGL drew.
struct shown_screen {
  std::vector<crui::area> places;
  std::vector<unsigned> middle;  // two bytes from the middle of each picture
};
struct recorder {
  std::vector<shown_screen> screens;
  int drawn = 0;
  void operator()(crui::area) { ++drawn; }
  void operator()(std::span<const crui::placed_picture> pictures) {
    shown_screen s;
    for (const auto& p : pictures) {
      s.places.push_back(p.where);
      const std::size_t at = p.stride * (static_cast<std::size_t>(height) / 2) + p.stride / 2;
      s.middle.push_back(std::to_integer<unsigned>(p.pixels[at]) << 8 | std::to_integer<unsigned>(p.pixels[at + 1]));
    }
    screens.push_back(std::move(s));
  }
};

constinit crui::frame<width, height> frame;
crui::pictures<width, height, 2> room;

void run(crui::application& app, int steps) {
  for (int i = 0; i < steps; ++i) app.advance(step_ms * ms), app.step();
}

std::size_t pages_in(lv_obj_t* holder) {
  std::size_t n = 0;
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(holder); ++i)
    if (lv_obj_get_child_count(lv_obj_get_child(holder, static_cast<std::int32_t>(i))) > 0) ++n;
  return n;
}

// The text of the one page that is built.
std::string_view text_of_the_page(lv_obj_t* holder) {
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(holder); ++i) {
    lv_obj_t* root = lv_obj_get_child(holder, static_cast<std::int32_t>(i));
    if (lv_obj_get_child_count(root) > 0) return lv_label_get_text(lv_obj_get_child(root, 0));
  }
  return {};
}

// A widget of LVGL's with nothing of a theme on it, over the top of the screen.
lv_obj_t* a_widget(lv_obj_t* parent) {
  lv_obj_t* made = lv_obj_create(parent);
  lv_obj_remove_style_all(made);
  lv_obj_set_size(made, width, height / 4);
  return made;
}

void make_transparent(lv_obj_t* widget, bool on) {
  lv_obj_set_style_opa(widget, on ? LV_OPA_TRANSP : LV_OPA_COVER, LV_PART_MAIN);
}

// The page that is left when a slide has ended: it stands at the origin and can be seen.
void one_page_stands(lv_obj_t* holder) {
  check(pages_in(holder) == 1);
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(holder); ++i) {
    lv_obj_t* root = lv_obj_get_child(holder, static_cast<std::int32_t>(i));
    if (lv_obj_get_child_count(root) == 0) continue;
    lv_obj_update_layout(root);
    check(lv_obj_get_x(root) == 0 && lv_obj_get_y(root) == 0 && !lv_obj_is_hidden(root));
  }
}

// A slide forward: the panel gets two pictures for each frame, the new page comes from the right and never moves
// back, the old one goes to the left, and LVGL's drawing does not reach the panel until the slide has ended.
void a_slide_is_shown_as_pictures(crui::application& app, crui::obj screen, recorder& panel) {
  current = step::one;
  auto w = crui::mount<pages>(screen);
  check(w.has_value());
  run(app, 3);
  panel.screens.clear();
  current = step::two;
  run(app, 4);  // the switch, at the next refresh
  const int drawn_at_start = panel.drawn;
  run(app, steps_into_a_slide);
  check(panel.drawn == drawn_at_start);  // LVGL drew nothing that reached the panel
  check(panel.screens.size() >= 3);
  std::int32_t entering_was = width, leaving_was = 0;
  for (const auto& s : panel.screens) {
    check(s.places.size() == 2);
    if (s.places.size() != 2) return;
    // The page that leaves is the first, under the one that enters.
    check(s.places[0].x <= leaving_was && s.places[0].x >= -width && s.places[1].x <= entering_was && s.places[1].x >= 0);
    check(s.places[0].y == 0 && s.places[1].y == 0 && s.places[1].width == width && s.places[1].height == height);
    check(s.middle[0] != s.middle[1]);  // two different pages
    leaving_was = s.places[0].x;
    entering_was = s.places[1].x;
  }
  check(entering_was < width && leaving_was < 0);
  run(app, steps_past_a_slide);
  // The last screen of pictures has the new page in its place, and then LVGL draws it.
  check(panel.screens.back().places.back().x == 0);
  check(panel.drawn > drawn_at_start);
  one_page_stands(w.root().raw());
}

// The way back comes from the left.
void the_way_back_is_shown_from_the_left(crui::application& app, crui::obj screen, recorder& panel) {
  current = step::two;
  auto w = crui::mount<pages>(screen);
  run(app, 3);
  panel.screens.clear();
  current = step::one;
  run(app, steps_into_a_slide);
  check(!panel.screens.empty() && panel.screens.back().places.size() == 2);
  if (panel.screens.empty() || panel.screens.back().places.size() != 2) return;
  check(panel.screens.back().places[1].x < 0 && panel.screens.back().places[0].x > 0);
  run(app, steps_past_a_slide);
  one_page_stands(w.root().raw());
}

// A page that comes from above moves along y.
void a_slide_from_above(crui::application& app, crui::obj screen, recorder& panel) {
  current = step::one;
  auto w = crui::mount<pages>(screen);
  run(app, 3);
  panel.screens.clear();
  current = step::above;
  run(app, steps_into_a_slide);
  check(!panel.screens.empty());
  if (panel.screens.empty()) return;
  const auto& entering = panel.screens.back().places.back();
  check(entering.x == 0 && entering.y < 0 && entering.y > -height);
  run(app, steps_past_a_slide);
  one_page_stands(w.root().raw());
}

// A change back half way turns the pages round, still as pictures, and the first page stands at the end.
void a_change_half_way_turns_the_pictures_round(crui::application& app, crui::obj screen, recorder& panel) {
  current = step::one;
  auto w = crui::mount<pages>(screen);
  run(app, 3);
  current = step::two;
  run(app, steps_into_a_slide);
  panel.screens.clear();
  const int drawn_half_way = panel.drawn;
  current = step::one;
  run(app, 5);
  check(!panel.screens.empty());
  check(panel.drawn == drawn_half_way);
  run(app, steps_past_a_slide);
  one_page_stands(w.root().raw());
  check(text_of_the_page(w.root().raw()) == "one");
}

// Changes that come at any moment of a slide, in any order, leave one page standing and LVGL drawing again.
void changes_at_any_moment_leave_one_page_and_a_drawing_display(crui::application& app, crui::obj screen, recorder& panel) {
  constexpr step values[] = {step::one, step::two, step::above};
  current = step::one;
  auto w = crui::mount<pages>(screen);
  // A widget beside the pages that is in sight in some rounds and transparent in the others.
  lv_obj_t* beside = a_widget(screen.raw());
  run(app, 3);
  unsigned seed = 12345;
  const auto next = [&seed](unsigned bound) {
    seed = seed * 1103515245u + 12345u;
    return (seed >> 16) % bound;
  };
  for (int round = 0; round < 200; ++round) {
    for (int change = 0; change < 4; ++change) {
      make_transparent(beside, next(2) == 0);
      current = values[next(3)];
      run(app, static_cast<int>(next(steps_past_a_slide / 2)) + 1);
    }
    run(app, steps_past_a_slide);
    one_page_stands(w.root().raw());
    const int drawn_before = panel.drawn;
    lv_obj_invalidate(screen.raw());
    run(app, 3);
    check(panel.drawn > drawn_before);  // the display is LVGL's again: a frozen display draws nothing
    if (failures != 0) break;
  }
  lv_obj_delete(beside);
}

// A page that fades changes more than its place: LVGL draws the slide.
void a_fade_is_drawn_by_lvgl(crui::application& app, crui::obj screen, recorder& panel) {
  current = step::one;
  auto w = crui::mount<pages>(screen);
  run(app, 3);
  panel.screens.clear();
  const int drawn_before = panel.drawn;
  current = step::faded;
  run(app, steps_past_a_slide);
  check(panel.screens.empty());
  check(panel.drawn > drawn_before);
  one_page_stands(w.root().raw());
}

// Slides from the first page to the second with `beside` on the screen, and says whether the panel got pictures.
bool slides_as_pictures(crui::application& app, crui::obj screen, recorder& panel, lv_obj_t* beside) {
  current = step::one;
  auto w = crui::mount<pages>(screen);
  lv_obj_move_foreground(beside);
  run(app, 3);
  panel.screens.clear();
  current = step::two;
  run(app, steps_past_a_slide);
  one_page_stands(w.root().raw());
  return !panel.screens.empty();
}

// Another widget beside the pages would be lost under the pictures: LVGL draws the slide.
void a_screen_with_more_than_the_pages_is_drawn_by_lvgl(crui::application& app, crui::obj screen, recorder& panel) {
  lv_obj_t* beside = a_widget(screen.raw());
  check(!slides_as_pictures(app, screen, panel, beside));
  lv_obj_delete(beside);
}

// A transparent widget beside the pages (a strip that only takes a swipe) is not lost under the pictures.
void a_transparent_widget_leaves_the_pictures(crui::application& app, crui::obj screen, recorder& panel) {
  lv_obj_t* beside = a_widget(screen.raw());
  make_transparent(beside, true);
  check(slides_as_pictures(app, screen, panel, beside));
  lv_obj_delete(beside);
}

// Nor is one that is hidden.
void a_hidden_widget_leaves_the_pictures(crui::application& app, crui::obj screen, recorder& panel) {
  lv_obj_t* beside = a_widget(screen.raw());
  lv_obj_set_hidden(beside, true);
  check(slides_as_pictures(app, screen, panel, beside));
  lv_obj_delete(beside);
}

// A widget with no ground that paints in a handler, as the parent of crui::painted does, is seen.
void a_widget_that_paints_itself_is_drawn_by_lvgl(crui::application& app, crui::obj screen, recorder& panel) {
  lv_obj_t* beside = a_widget(screen.raw());
  lv_obj_add_event_cb(beside, [](lv_event_t*) {}, LV_EVENT_DRAW_MAIN_END, nullptr);
  check(!slides_as_pictures(app, screen, panel, beside));
  lv_obj_delete(beside);
}

// The same holds on the layer above every screen.
void a_widget_on_the_top_layer_is_drawn_by_lvgl(crui::application& app, crui::obj screen, recorder& panel) {
  lv_obj_t* above = a_widget(lv_display_get_layer_top(lv_obj_get_display(screen.raw())));
  check(!slides_as_pictures(app, screen, panel, above));
  make_transparent(above, true);
  check(slides_as_pictures(app, screen, panel, above));
  lv_obj_delete(above);
}

// Pages inside a screen of a navigator slide as pictures, and so do the navigator's screens: the strip that takes
// the swipe back, which the library lays beside them, is nothing to see.
void pages_in_a_navigator_slide_as_pictures(crui::application& app, crui::obj screen, recorder& panel) {
  current = step::one;
  auto w = crui::mount<journey>(screen);
  check(w.has_value());
  run(app, 3);
  panel.screens.clear();
  current = step::two;
  run(app, steps_past_a_slide);
  check(!panel.screens.empty());
  panel.screens.clear();
  where.go(place::other);
  run(app, steps_past_a_slide);
  check(!panel.screens.empty());
  where.back();
  run(app, steps_past_a_slide);
}

// A widget that comes into sight while the pictures slide is drawn when they have ended: the display is LVGL's
// again and the whole screen is marked.
void a_widget_that_appears_in_a_slide_is_drawn_at_its_end(crui::application& app, crui::obj screen, recorder& panel) {
  lv_obj_t* beside = a_widget(screen.raw());
  make_transparent(beside, true);
  current = step::one;
  auto w = crui::mount<pages>(screen);
  lv_obj_move_foreground(beside);
  run(app, 3);
  panel.screens.clear();
  current = step::two;
  run(app, 4 + steps_into_a_slide);
  check(!panel.screens.empty());
  const int drawn_in_the_slide = panel.drawn;
  make_transparent(beside, false);
  run(app, steps_past_a_slide);
  check(panel.drawn > drawn_in_the_slide);
  one_page_stands(w.root().raw());
  lv_obj_delete(beside);
}

// A tree that ends while its pages slide gives the display back: the next tree is drawn.
void a_tree_that_ends_in_a_slide_gives_the_display_back(crui::application& app, crui::obj screen, recorder& panel) {
  current = step::one;
  {
    auto w = crui::mount<pages>(screen);
    run(app, 3);
    current = step::two;
    run(app, steps_into_a_slide);
    check(!panel.screens.empty());
  }
  panel.screens.clear();
  const int drawn_before = panel.drawn;
  auto again = crui::mount<pages>(screen);
  run(app, steps_into_a_slide);
  check(panel.drawn > drawn_before);
  check(panel.screens.empty());
  run(app, steps_past_a_slide);
}

// Without room the display slides the pages themselves.
void without_room_lvgl_draws_the_slide(crui::application& app, crui::obj screen, recorder& panel) {
  current = step::one;
  auto w = crui::mount<pages>(screen);
  run(app, 3);
  panel.screens.clear();
  const int drawn_before = panel.drawn;
  current = step::two;
  run(app, steps_past_a_slide);
  check(panel.screens.empty() && panel.drawn > drawn_before);
  one_page_stands(w.root().raw());
}

}  // namespace

int main() {
  crui::application app;
  static recorder panel;
  crui::display display{app, frame, panel};
  auto screen = display.screen();

  without_room_lvgl_draws_the_slide(app, screen, panel);
  display.slide_with(room);
  a_slide_is_shown_as_pictures(app, screen, panel);
  the_way_back_is_shown_from_the_left(app, screen, panel);
  a_slide_from_above(app, screen, panel);
  a_change_half_way_turns_the_pictures_round(app, screen, panel);
  changes_at_any_moment_leave_one_page_and_a_drawing_display(app, screen, panel);
  a_fade_is_drawn_by_lvgl(app, screen, panel);
  a_screen_with_more_than_the_pages_is_drawn_by_lvgl(app, screen, panel);
  a_transparent_widget_leaves_the_pictures(app, screen, panel);
  a_hidden_widget_leaves_the_pictures(app, screen, panel);
  a_widget_that_paints_itself_is_drawn_by_lvgl(app, screen, panel);
  a_widget_on_the_top_layer_is_drawn_by_lvgl(app, screen, panel);
  pages_in_a_navigator_slide_as_pictures(app, screen, panel);
  a_widget_that_appears_in_a_slide_is_drawn_at_its_end(app, screen, panel);
  a_tree_that_ends_in_a_slide_gives_the_display_back(app, screen, panel);
  return failures == 0 ? 0 : 1;
}
