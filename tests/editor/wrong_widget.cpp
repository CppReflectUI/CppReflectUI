// A widget that LVGL does not have, and an id that the tree does not have, are marked
// where they are written. Read by Clang with the editor stubs only (the test
// editor_wrong_widget).
#include <crui/crui.hpp>

constexpr auto spin = crui::widget<"spinbocks">({.value = 1});  // expected-error {{constraints not satisfied}}

crui::view<"sliderr"> not_a_view;  // expected-error {{constraints not satisfied}}

constexpr auto ui = crui::column[crui::arc({.id = "speedo"}), crui::widget<"spinbox">({.id = "count", .ext_click_area = 24})];

void use(crui::obj screen) {
  auto root = crui::mount<ui>(screen);
  root->get<"speedo">().set({.value = 1});
  root->get<"speedometer">();  // expected-error {{no matching member function for call to 'get'}}
  root->get<"speedo">().set({.text = "no"});  // expected-error {{no matching member function for call to 'set'}}
}
