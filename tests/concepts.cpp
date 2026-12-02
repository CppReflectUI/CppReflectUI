// The concepts a user writes a reusable part with, and what satisfies each (docs/concepts.md).
// Nothing runs: it compiles or it does not.

#include <crui/font.hpp>
#include <crui/crui.hpp>
#include <crui/pointer.hpp>
#include <crui/repeat.hpp>

#include <mp-units/systems/si.h>

#include <concepts>
#include <string>

namespace {

using namespace crui::units;
using namespace mp_units::si::unit_symbols;

void function() {}
void with_event(crui::event) {}
constexpr auto no_captures = [] {};
constexpr auto event_no_captures = [](crui::event) {};
int count_ = 0;
auto one_pointer = [p = &count_] { ++*p; };
struct callable_object {
  void operator()() const {}
};

// crui::event_handler: a function, a lambda or an object that takes an event or nothing.
// What joins the application's loop, and what a window offers a display and a pointer.
struct a_source {
  void poll() {}
};
struct a_waiting_source {
  void poll() {}
  void wait(crui::duration) {}
};
struct a_window {
  void attach(crui::display&) {}
  void detach(crui::display&) {}
  void attach(crui::pointer_feed) {}
  void detach(crui::pointer_feed) {}
  void hide() {}
  void show() {}
};
static_assert(crui::loop_source<a_source> && !crui::waiting_loop_source<a_source>);
static_assert(crui::waiting_loop_source<a_waiting_source> && !crui::loop_source<int>);
static_assert(crui::attached_panel<a_window> && crui::hideable_panel<a_window> && crui::pointer_feeder<a_window>);
static_assert(!crui::attached_panel<a_source> && !crui::hideable_panel<a_source> && !crui::pointer_feeder<a_source>);

static_assert(crui::event_handler<void (*)()>);
static_assert(crui::event_handler<void (*)(crui::event)>);
static_assert(crui::event_handler<decltype(function)>);
static_assert(crui::event_handler<decltype(with_event)>);
static_assert(crui::event_handler<decltype(no_captures)>);
static_assert(crui::event_handler<decltype(event_no_captures)>);
static_assert(crui::event_handler<decltype(one_pointer)>);
static_assert(crui::event_handler<callable_object>);
static_assert(!crui::event_handler<int>);
static_assert(!crui::event_handler<const char*>);
static_assert(!crui::event_handler<void (*)(int)>);
static_assert(!crui::event_handler<decltype([](int, int) {})>);

// crui::repeat_part: the part of crui::for_each runs in the compiler, so it captures nothing.
constexpr auto generic_part = []<int> { return 0; };
static_assert(crui::repeat_part<decltype(generic_part)>);
static_assert(crui::repeat_part<decltype(no_captures)>);
static_assert(!crui::repeat_part<decltype(one_pointer)>);
static_assert(!crui::repeat_part<void (*)()>);
static_assert(!crui::repeat_part<int>);

// crui::tree_handler: what a constexpr tree can hold, so no capture at all.
static_assert(crui::tree_handler<void (*)()>);
static_assert(crui::tree_handler<void (*)(crui::event)>);
static_assert(crui::tree_handler<decltype(function)>);
static_assert(crui::tree_handler<decltype(with_event)>);
static_assert(crui::tree_handler<decltype(no_captures)>);
static_assert(crui::tree_handler<decltype(event_no_captures)>);
static_assert(!crui::tree_handler<decltype(one_pointer)>);  // a capture of one pointer is for view.on<>()
static_assert(!crui::tree_handler<callable_object>);        // an object has state, even if empty
static_assert(!crui::tree_handler<int>);
static_assert(!crui::tree_handler<void (*)(int)>);
static_assert(crui::event_handler<decltype(one_pointer)> && crui::event_handler<callable_object>);

// crui::dependency: a state or a computed, never a value or a pointer to one.
constinit crui::state<crui::counter> clicks{crui::counter{}};
constinit crui::state<bool> on{false};
constinit crui::state<bool> armed{false};
inline const crui::computed both{[](bool a, bool b) { return a && b; }, on, armed};
static_assert(crui::dependency<decltype(clicks)>);
static_assert(crui::dependency<decltype(on)>);
static_assert(crui::dependency<std::remove_cvref_t<decltype(both)>>);
static_assert(!crui::dependency<bool>);
static_assert(!crui::dependency<crui::counter>);
static_assert(!crui::dependency<crui::state<bool>*>);
static_assert(!crui::dependency<int>);

// crui::state_value: what a state can hold.
static_assert(crui::state_value<bool>);
static_assert(crui::state_value<crui::counter>);
static_assert(crui::state_value<lv_color_t>);
static_assert(crui::state_value<const char*>);
static_assert(crui::state_value<mp_units::quantity<km / h, int>>);
static_assert(!crui::state_value<double>);
static_assert(!crui::state_value<std::string>);
static_assert(!crui::state_value<mp_units::quantity<km / h, double>>);

// crui::tree_node: what crui::button(...) and a part make, also by reference.
constexpr auto leaf = crui::label({.text = "A"});
constexpr auto parent = crui::group({})[leaf];
static_assert(crui::tree_node<decltype(leaf)>);
static_assert(crui::tree_node<const decltype(parent)&>);
static_assert(!crui::tree_node<int>);
static_assert(!crui::tree_node<crui::obj>);
static_assert(!crui::tree_node<decltype(clicks)>);

// crui::view_value: a view of a widget.
static_assert(crui::view_value<crui::obj>);
static_assert(crui::view_value<crui::view<"label">>);
static_assert(!crui::view_value<lv_obj_t*>);
static_assert(!crui::view_value<decltype(leaf)>);

// crui::style_value: the type of `.style`.
constexpr auto card = crui::style({.radius = crui::raw(4 * px)});
static_assert(crui::style_value<decltype(card)>);
static_assert(crui::style_value<std::remove_cvref_t<const decltype(card)&>>);
static_assert(!crui::style_value<int>);
static_assert(!crui::style_value<lv_color_t>);

// What crui::style_value guards in the functions that take a style: a value that is not one
// matches none of them, so the call is refused at its line and not inside the body.
// (Each probe is a concept: a requires expression outside a template is not a test of overloads.)
using style_t = std::remove_cvref_t<decltype(card)>;
using crui::detail::not_a_dependency;  // any type of crui::detail that is not a style
template <class S>
concept takes_is_set = requires(const S& s) { crui::detail::is_set(s); };
template <class S>
concept takes_sets_a_value = requires(const S& s) { crui::detail::sets_a_value(s); };
template <class S>
concept takes_apply_style_local = requires(lv_obj_t* o, const S& s) {
  crui::detail::apply_style_local(o, s, LV_PART_MAIN);
};
template <class S>
concept takes_set_style_members = requires(const S& s) { crui::detail::set_style_members(s); };
template <class S>
concept merges_styles = requires(S a, S b) { a | b; };
template <class S, class T>
concept merges_token = requires(S s, crui::token<T> t) { s | t; };
static_assert(takes_is_set<style_t> && !takes_is_set<int>);
static_assert(takes_sets_a_value<style_t> && !takes_sets_a_value<int>);
static_assert(takes_apply_style_local<style_t> && !takes_apply_style_local<int>);
static_assert(takes_set_style_members<style_t> && !takes_set_style_members<int>);
// The merge operators: a style takes a style or a composite token, and nothing else does.
static_assert(merges_styles<style_t> && !merges_styles<not_a_dependency>);
static_assert(merges_token<style_t, crui::shadow_token> && !merges_token<int, crui::shadow_token>);
static_assert(merges_token<style_t, crui::border_token> && !merges_token<int, crui::border_token>);
static_assert(merges_token<style_t, crui::typography_token> && !merges_token<int, crui::typography_token>);
static_assert(merges_token<style_t, crui::transition_token> && !merges_token<int, crui::transition_token>);

// crui::token_value and crui::token_of.
static_assert(crui::token_value<crui::token<lv_color_t>>);
static_assert(crui::token_value<const crui::token<crui::length>&>);
static_assert(crui::token_of<crui::token<lv_color_t>, lv_color_t>);
static_assert(crui::token_of<const crui::token<crui::length>&, crui::length>);
static_assert(!crui::token_of<crui::token<lv_color_t>, crui::length>);
static_assert(!crui::token_value<lv_color_t>);
static_assert(!crui::token_value<crui::raw_value<lv_color_t>>);  // a reasoned exception, not a token
static_assert(!crui::token_value<int>);
struct colour_pair {
  crui::token<lv_color_t> from;
  crui::token<lv_color_t> to;
};
static_assert(!crui::token_value<colour_pair>);  // a group of tokens is not one

// crui::font_value: what `.text_font` takes.
static_assert(crui::font_value<crui::token<const lv_font_t*>>);
static_assert(crui::font_value<const crui::token<const lv_font_t*>&>);
static_assert(crui::font_value<crui::raw_value<const lv_font_t*>>);
static_assert(crui::font_value<crui::font_binding>);
static_assert(!crui::font_value<const lv_font_t*>);  // not a design value
static_assert(!crui::font_value<crui::token<lv_color_t>>);
static_assert(!crui::font_value<crui::token<crui::typography_token>>);  // a recipe: crui::typeface makes the font
static_assert(!crui::font_value<int>);

// The names of the library's own code are the public ones.
static_assert(std::is_same_v<crui::view<"obj">, crui::obj>);

}  // namespace

int main() {}
