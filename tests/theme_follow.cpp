// display.follow(state, themes): the display's theme is the one of the state's value, and a change of the
// value restyles every widget in place. Signal's day and dark flip a button, an arc and the screen.
//
//   theme_follow <day reference.png> <dark reference.png>
//   theme_follow shape        (ends in a contract violation: two themes of different shapes)
//   theme_follow <case>       (each of the cases in main ends in a contract violation)

#include <crui/crui.hpp>
#include <crui/signal.hpp>
#include <crui/theme.hpp>

#include "check.hpp"

#include <cstddef>
#include <cstring>

// The themes of this test's displays, which the check of the text reads.
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::day, crui::signal::dark>;

namespace {

using namespace crui::units;
using crui::signal::mode;

// A display starts with the first theme the program declares, whatever its width; a width of nothing reads none.
static_assert(!crui::detail::theme_of_the_program<1>().empty());
static_assert(crui::detail::theme_of_the_program<0>().empty());
static_assert(crui::detail::theme_of_the_program<-1>().empty());

constexpr auto ui = crui::column({.size = {160 * px, 120 * px}},
                               crui::button({.id = "start", .ext_click_area = 24}, crui::label({.text = "Start"})),
                               crui::arc({.id = "ring", .size = {60 * px, 60 * px}, .value = 60}),
                               crui::group({.id = "group"}, crui::button({.id = "inner", .ext_click_area = 24})));

constinit crui::frame<160, 120> frame;
constinit crui::state<mode> chosen{mode::day};

bool same(lv_color_t a, lv_color_t b) { return a.red == b.red && a.green == b.green && a.blue == b.blue; }
lv_color_t bg(lv_obj_t* o) { return lv_obj_get_style_bg_color(o, LV_PART_MAIN); }
lv_color_t ring_of(lv_obj_t* o) { return lv_obj_get_style_arc_color(o, LV_PART_INDICATOR); }

std::size_t used_bytes() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.total_size - m.free_size;
}

template <class Tokens>
void shows(crui::mounted<ui>& root, crui::display& display, const Tokens& tok) {
  check(same(bg(display.screen().raw()), *tok.color.ground));
  check(same(bg(root.get<"start">().raw()), *tok.color.active));
  check(same(ring_of(root.get<"ring">().raw()), *tok.color.active));
  check(same(lv_obj_get_style_text_color(root.get<"start">().raw(), LV_PART_MAIN), *tok.color.on_active));
}

void the_display_follows_the_state(const char* day_picture, const char* dark_picture) {
  crui::application app;
  crui::display display{app, frame};
  display.follow(chosen, {crui::signal::day, crui::signal::dark});

  auto root = crui::mount<ui>(display.screen());
  check(root.has_value());
  if (!root) return;
  shows(*root, display, crui::signal::day_tokens);
  check(lv_test_screenshot_compare(day_picture) == LV_TEST_SCREENSHOT_RESULT_PASSED);

  chosen = mode::dark;
  shows(*root, display, crui::signal::dark_tokens);
  // A button in a group is a button of the theme; the group itself held none.
  check(same(bg(root->get<"inner">().raw()), *crui::signal::dark_tokens.color.active));
  check(lv_test_screenshot_compare(dark_picture) == LV_TEST_SCREENSHOT_RESULT_PASSED);

  // A widget made after the switch gets the new theme.
  lv_obj_t* late = lv_button_create(display.screen().raw());
  check(same(bg(late), *crui::signal::dark_tokens.color.active));

  chosen = mode::day;
  shows(*root, display, crui::signal::day_tokens);
  check(same(bg(late), *crui::signal::day_tokens.color.active));
  chosen = mode::day;  // the same value: nothing happens
  check(same(bg(late), *crui::signal::day_tokens.color.active));

  // LVGL makes a few things of its own on the first change of a screen that was drawn. Then a switch
  // restyles in place: nothing is allocated or freed, in either direction.
  chosen = mode::dark;
  chosen = mode::day;
  const auto before = used_bytes();
  chosen = mode::dark;
  check(used_bytes() == before);
  chosen = mode::day;
  check(used_bytes() == before);
  chosen = mode::dark;
}

// A state that is deleted while the display lives, and a display that is deleted while the state lives.
void either_may_end_first() {
  crui::application app;
  {
    crui::state<mode> brief{mode::dark};
    crui::display display{app, frame};
    display.follow(brief, {crui::signal::day, crui::signal::dark});
    check(same(bg(display.screen().raw()), *crui::signal::dark_tokens.color.ground));
    brief.reset();  // the state ends its watchers; the display still shows dark
    check(same(bg(display.screen().raw()), *crui::signal::dark_tokens.color.ground));
  }
  chosen = mode::day;
  {
    crui::display display{app, frame};
    display.follow(chosen, {crui::signal::day, crui::signal::dark});
  }
  chosen = mode::dark;  // no display follows it any more
  check(chosen.get() == mode::dark);
}

// A display that has a theme of its own, of the shape of the themes it then follows.
void a_theme_of_the_constructor_is_the_first_one() {
  crui::application app;
  crui::display display{app, frame, crui::signal::day};
  display.follow(chosen, {crui::signal::day, crui::signal::dark});
  check(same(bg(display.screen().raw()), *crui::signal::dark_tokens.color.ground));  // chosen is dark
  chosen = mode::day;
  check(same(bg(display.screen().raw()), *crui::signal::day_tokens.color.ground));
}

constexpr auto other_shape = crui::theme({.screen = {.style = {.bg_color = crui::raw(lv_color_t{.blue = 1, .green = 2, .red = 3})}}});

void themes_of_two_shapes() {
  crui::application app;
  crui::display display{app, frame};
  display.follow(chosen, {crui::signal::day, other_shape});  // the contract ends the program here
}

// A display follows a state of an enum: one theme for each enumerator, in their order.
template <class S>
concept follows = requires(crui::display& d, const S& s) { d.follow(s, {crui::signal::day, crui::signal::dark}); };
static_assert(follows<crui::state<mode>> && !follows<crui::state<bool>>);

enum class one { only };
enum class three { a, b, c };
enum class eight { a, b, c, d, e, f, g, h };
enum class nine { a, b, c, d, e, f, g, h, i };
constinit crui::state<one> single{one::only};
constinit crui::state<three> trio{three::a};
constinit crui::state<eight> octet{eight::h};
constinit crui::state<nine> nonet{nine::a};

// As many themes as a display can follow, the most there is room for.
void the_most_themes() {
  crui::application app;
  crui::display display{app, frame};
  display.follow(octet, {crui::signal::day, crui::signal::dark, crui::signal::day, crui::signal::dark, crui::signal::day,
                         crui::signal::dark, crui::signal::day, crui::signal::dark});
  check(same(bg(display.screen().raw()), *crui::signal::dark_tokens.color.ground));  // the eighth
  octet = eight::a;
  check(same(bg(display.screen().raw()), *crui::signal::day_tokens.color.ground));
}

// Each of these breaks a precondition of follow(), or a contract inside it.
void one_theme() {
  crui::application app;
  crui::display display{app, frame};
  display.follow(single, {crui::signal::day});
}

void more_themes_than_room() {
  crui::application app;
  crui::display display{app, frame};
  display.follow(nonet, {crui::signal::day, crui::signal::dark, crui::signal::day, crui::signal::dark, crui::signal::day,
                         crui::signal::dark, crui::signal::day, crui::signal::dark, crui::signal::day});
}

void fewer_themes_than_values() {
  crui::application app;
  crui::display display{app, frame};
  display.follow(trio, {crui::signal::day, crui::signal::dark});
}

void more_themes_than_values() {
  crui::application app;
  crui::display display{app, frame};
  display.follow(chosen, {crui::signal::day, crui::signal::dark, crui::signal::day});
}

void following_twice() {
  crui::application app;
  crui::display display{app, frame};
  display.follow(chosen, {crui::signal::day, crui::signal::dark});
  display.follow(chosen, {crui::signal::day, crui::signal::dark});
}

void a_constructor_theme_of_another_shape() {
  crui::application app;
  crui::display display{app, frame, other_shape};
  display.follow(chosen, {crui::signal::day, crui::signal::dark});
}

// LVGL's heap has no room for the theme that the first switch makes.
void no_room_for_the_theme() {
  crui::application app;
  crui::display display{app, frame, crui::theme_styles{}};
  for (std::size_t size = std::size_t{1} << 24; size > 0; size /= 2)
    while (lv_malloc(size) != nullptr) {
    }
  display.follow(chosen, {crui::signal::day, crui::signal::dark});
}

struct violation {
  const char* name;
  void (*run)();
};
constexpr violation violations[] = {
    {"shape", &themes_of_two_shapes},
    {"one_theme", &one_theme},
    {"more_themes_than_room", &more_themes_than_room},
    {"fewer_themes_than_values", &fewer_themes_than_values},
    {"more_themes_than_values", &more_themes_than_values},
    {"following_twice", &following_twice},
    {"constructor_shape", &a_constructor_theme_of_another_shape},
    {"no_room_for_the_theme", &no_room_for_the_theme},
};

}  // namespace

int main(int argc, char** argv) {
  for (const violation& v : violations)
    if (argc == 2 && std::strcmp(argv[1], v.name) == 0) {
      v.run();
      std::printf("no contract violation\n");
      return 0;
    }
  if (argc != 3) {
    std::printf("usage: theme_follow <day reference.png> <dark reference.png>\n");
    return 2;
  }
  chosen = mode::day;
  the_display_follows_the_state(argv[1], argv[2]);
  chosen = mode::dark;
  either_may_end_first();
  chosen = mode::dark;
  a_theme_of_the_constructor_is_the_first_one();
  the_most_themes();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
