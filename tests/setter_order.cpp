// The setters of a widget are called in the order of its props, unless include/crui/detail/setter_order.hpp
// says otherwise. Each rule of that table has a test here that reads what LVGL did, for a tree
// and for view.set(). The members are written in the order of the props: the order of the calls
// is what differs.

#include <crui/crui.hpp>

#include "check.hpp"

namespace {

constinit crui::frame<64, 48> frame;

constexpr const char* const keys[] = {"A", "B", "C", nullptr};
// The second button is checked, and every button can be.
constexpr lv_buttonmatrix_ctrl_t controls[] = {LV_BUTTONMATRIX_CTRL_CHECKABLE,
                                               static_cast<lv_buttonmatrix_ctrl_t>(LV_BUTTONMATRIX_CTRL_CHECKABLE | LV_BUTTONMATRIX_CTRL_CHECKED),
                                               LV_BUTTONMATRIX_CTRL_CHECKABLE};

// Every rule names a widget and a property that exist, and the table is the one the tests below cover.
template <class Props>
consteval bool has_member(std::string_view name) {
  for (auto m : std::meta::nonstatic_data_members_of(^^Props, std::meta::access_context::unchecked()))
    if (std::meta::identifier_of(m) == name) return true;
  return false;
}
static_assert(has_member<crui::props<"buttonmatrix">>("map") && has_member<crui::props<"buttonmatrix">>("ctrl_map"));
static_assert(has_member<crui::props<"buttonmatrix">>("button_ctrl") && has_member<crui::props<"buttonmatrix">>("button_ctrl_all"));
static_assert(has_member<crui::props<"textarea">>("cursor_pos"));
// A new rule needs a test in this file, and its widget a line here.
static_assert(crui::detail::has_setter_rule<"buttonmatrix"> && crui::detail::has_setter_rule<"textarea">);
static_assert(!crui::detail::has_setter_rule<"label"> && !crui::detail::has_setter_rule<"roller">);
static_assert(crui::detail::setter_phase_of<"buttonmatrix">("map") == crui::detail::setter_first);
static_assert(crui::detail::setter_phase_of<"buttonmatrix">("ctrl_map") == crui::detail::setter_last);
static_assert(crui::detail::setter_phase_of<"buttonmatrix">("button_ctrl") == crui::detail::setter_last);
static_assert(crui::detail::setter_phase_of<"buttonmatrix">("button_ctrl_all") == crui::detail::setter_last);
static_assert(crui::detail::setter_phase_of<"textarea">("cursor_pos") == crui::detail::setter_last);
static_assert(crui::detail::setter_phase_of<"buttonmatrix">("one_checked") == crui::detail::setter_normal);
static_assert(crui::detail::setter_phase_of<"label">("map") == crui::detail::setter_normal);

// The three phases are -1, 0 and 1: the order of the groups is the number plus one.
static_assert(crui::detail::setter_first == -1 && crui::detail::setter_normal == 0 && crui::detail::setter_last == 1);

// A widget has a rule by its name alone, not by where its name sorts: widgets on both sides of the two
// that have one in alphabetical order have none, and none of their names is first or last.
static_assert(!crui::detail::has_setter_rule<"arc"> && !crui::detail::has_setter_rule<"bar"> &&
              !crui::detail::has_setter_rule<"button"> && !crui::detail::has_setter_rule<"tileview"> &&
              !crui::detail::has_setter_rule<"win"> && !crui::detail::has_setter_rule<"table">);

// Every property of the two widgets that have rules has the phase that the rules give, and no other
// property is first or last: a name that sorts before or after a rule's name is not that rule.
template <crui::detail::fixed W>
consteval bool phases_are_the_rules() {
  using namespace std::string_view_literals;
  for (auto m : std::meta::nonstatic_data_members_of(^^crui::props<W>, std::meta::access_context::unchecked())) {
    const std::string_view name = std::meta::identifier_of(m);
    int expected = crui::detail::setter_normal;
    if constexpr (W.sv() == "buttonmatrix"sv) {
      if (name == "map"sv) expected = crui::detail::setter_first;
      if (name == "ctrl_map"sv || name == "button_ctrl"sv || name == "button_ctrl_all"sv) expected = crui::detail::setter_last;
    } else {
      if (name == "cursor_pos"sv) expected = crui::detail::setter_last;
    }
    if (crui::detail::setter_phase_of<W>(name) != expected) return false;
  }
  return true;
}
static_assert(phases_are_the_rules<"buttonmatrix">() && phases_are_the_rules<"textarea">());

// The names of a rule on a widget that has none, and on the other widget that has rules.
static_assert(crui::detail::setter_phase_of<"arc">("map") == crui::detail::setter_normal &&
              crui::detail::setter_phase_of<"arc">("cursor_pos") == crui::detail::setter_normal &&
              crui::detail::setter_phase_of<"arc">("ctrl_map") == crui::detail::setter_normal &&
              crui::detail::setter_phase_of<"tileview">("map") == crui::detail::setter_normal &&
              crui::detail::setter_phase_of<"tileview">("cursor_pos") == crui::detail::setter_normal &&
              crui::detail::setter_phase_of<"label">("cursor_pos") == crui::detail::setter_normal &&
              crui::detail::setter_phase_of<"button">("button_ctrl") == crui::detail::setter_normal &&
              crui::detail::setter_phase_of<"textarea">("map") == crui::detail::setter_normal &&
              crui::detail::setter_phase_of<"buttonmatrix">("cursor_pos") == crui::detail::setter_normal);

constexpr auto matrix = crui::widget<"buttonmatrix">({.id = "keys", .ctrl_map = controls, .map = keys, .one_checked = true});
constexpr auto area = crui::textarea({.id = "area", .cursor_pos = 2, .ext_click_area = 24, .one_line = true, .text = "Block"});
constexpr auto one_button = crui::widget<"buttonmatrix">({.id = "keys", .button_ctrl = {1, "checked"}, .map = keys, .one_checked = true});
constexpr auto all_buttons = crui::widget<"buttonmatrix">({.id = "keys", .button_ctrl_all = "checked", .map = keys, .one_checked = true});
constexpr auto empty_matrix = crui::widget<"buttonmatrix">({.id = "keys"});
constexpr auto empty_area = crui::textarea({.id = "area", .ext_click_area = 24, .one_line = true});

bool checked(lv_obj_t* obj, std::uint32_t button) {
  return lv_buttonmatrix_has_button_ctrl(obj, button, LV_BUTTONMATRIX_CTRL_CHECKED);
}

// A new map clears the controls, and set_one_checked checks the first button again: so the map
// comes first and ctrl_map last, whatever the order of the names.
void a_tree_sets_the_map_before_the_controls(crui::display& display) {
  auto root = crui::mount<matrix>(display.screen());
  check(root.has_value());
  if (!root) return;
  lv_obj_t* obj = root->get<"keys">().raw();
  check(!checked(obj, 0));
  check(checked(obj, 1));
  check(!checked(obj, 2));
}

void a_set_does_the_same(crui::display& display) {
  auto root = crui::mount<empty_matrix>(display.screen());
  if (!root) return;
  root->get<"keys">().set({.ctrl_map = controls, .map = keys, .one_checked = true});
  lv_obj_t* obj = root->get<"keys">().raw();
  check(!checked(obj, 0));
  check(checked(obj, 1));
  check(!checked(obj, 2));
}

// set_one_checked clears CHECKED on every button but the first, so button_ctrl comes after it and
// button 1 stays checked; button_ctrl_all sets CHECKED on each button in turn, and with one_checked
// the last one stays.
void button_ctrl_comes_after_one_checked(crui::display& display) {
  auto root = crui::mount<one_button>(display.screen());
  check(root.has_value());
  if (!root) return;
  lv_obj_t* obj = root->get<"keys">().raw();
  check(!checked(obj, 0));
  check(checked(obj, 1));
  check(!checked(obj, 2));
}

void button_ctrl_all_comes_after_one_checked(crui::display& display) {
  auto root = crui::mount<all_buttons>(display.screen());
  if (!root) return;
  lv_obj_t* obj = root->get<"keys">().raw();
  check(!checked(obj, 0));
  check(!checked(obj, 1));
  check(checked(obj, 2));
}

void a_set_does_the_same_for_button_ctrl(crui::display& display) {
  auto root = crui::mount<empty_matrix>(display.screen());
  if (!root) return;
  // The button is a value the compiler cannot fold.
  const volatile int button = 1;
  root->get<"keys">().set({.button_ctrl = {button, "checked"}, .map = keys, .one_checked = true});
  lv_obj_t* obj = root->get<"keys">().raw();
  check(!checked(obj, 0));
  check(checked(obj, 1));
  check(!checked(obj, 2));
}

void a_set_does_the_same_for_button_ctrl_all(crui::display& display) {
  auto root = crui::mount<empty_matrix>(display.screen());
  if (!root) return;
  root->get<"keys">().set({.button_ctrl_all = "checked", .map = keys, .one_checked = true});
  lv_obj_t* obj = root->get<"keys">().raw();
  check(!checked(obj, 0));
  check(!checked(obj, 1));
  check(checked(obj, 2));
}

// set_text moves the cursor to the end, so the cursor position is set after the text.
void a_tree_sets_the_cursor_after_the_text(crui::display& display) {
  auto root = crui::mount<area>(display.screen());
  check(root.has_value());
  if (!root) return;
  check(lv_textarea_get_cursor_pos(root->get<"area">().raw()) == 2);
}

void a_set_does_the_same_for_the_cursor(crui::display& display) {
  auto root = crui::mount<empty_area>(display.screen());
  if (!root) return;
  // The position is a value the compiler cannot fold.
  const volatile int position = 3;
  root->get<"area">().set({.cursor_pos = position, .text = "Notes!"});
  check(lv_textarea_get_cursor_pos(root->get<"area">().raw()) == 3);
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  a_tree_sets_the_map_before_the_controls(display);
  a_set_does_the_same(display);
  button_ctrl_comes_after_one_checked(display);
  button_ctrl_all_comes_after_one_checked(display);
  a_set_does_the_same_for_button_ctrl(display);
  a_set_does_the_same_for_button_ctrl_all(display);
  a_tree_sets_the_cursor_after_the_text(display);
  a_set_does_the_same_for_the_cursor(display);
  return failures == 0 ? 0 : 1;
}
