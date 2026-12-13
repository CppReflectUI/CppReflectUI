#pragma once

// Editor stub of crui/animate.hpp: animations a coroutine can wait for.
//
//   co_await crui::animate(arc, {.value = {0, 100}}, 300 * crui::ms);
//   co_await crui::animate(arc, {.width = {80 * crui::px, 120 * crui::px}}, 200 * crui::ms, crui::ease::in_quad);
//   co_await crui::animate(label, {.opa = {0 * crui::pct, 100 * crui::pct}}, 220 * crui::ms);
//   co_await crui::animate(crui::in<"knob", "pressed">(arc), {.opa = {20 * crui::pct, 100 * crui::pct}}, 120 * crui::ms);

#include <crui/easing.hpp>
#include <crui/generated.hpp>
#include <crui/props.hpp>
#include <crui/state.hpp>
#include <crui/task.hpp>
#include <crui/units.hpp>
#include <crui/values.hpp>
#include <crui/view.hpp>

namespace crui {

/// The properties of a widget that can be animated, each with its two ends: those
/// that take one number, length, angle or opacity, and then the style properties of the main part that
/// take one. The width "" is the style properties alone, as crui::in takes them.
template <detail::fixed W>
  requires(W.sv().empty() || detail::known_widget<W>)
using animatable = typename stub::animatable_for<W>::type;

/// The style properties alone, as crui::in takes them.
template <class D = void>
using animatable_style = typename stub::animatable_for<"">::type;

/// Runs one property of a widget from one value to another:
///   bool finished = co_await crui::animate(arc, {.value = {0, 100}}, 300 * crui::ms);
/// The result is false when something stopped the animation. A fourth argument says
/// how the value moves: crui::ease::in_quad, a cubicBezier token, or a crui::bezier.
template <detail::fixed W>
detail::source<bool> animate(view<W> widget, const typename stub::animatable_for<W>::type& what, duration time,
                             const easing& how = {});

/// Moves a state from the value it has to another; what follows the state follows the move:
///   co_await crui::animate(pan, -128 * crui::px, 300 * crui::ms, crui::ease::out);
/// The state holds one whole number: a length, a percentage, a count, a named number, a quantity.
template <class T, class O>
detail::source<bool> animate(state<T, O>& moved, std::type_identity_t<T> to, duration time, const easing& how = {}) {
  __builtin_unreachable();
}

/// A widget and the part and the state whose local style values crui::animate moves: crui::in<"knob">(view).
template <detail::fixed W, unsigned Selector>
struct view_in {
  view<W> widget;
};

/// Names the part and the state of a style animation: one name is a part or a state, two are the part
/// and then the state. crui::animate(crui::in<"knob", "pressed">(arc), {.opa = {...}}, 120 * crui::ms).
template <detail::fixed First, detail::fixed... Rest, detail::fixed W>
constexpr view_in<W, 0> in(view<W> widget) {
  return {widget};
}

template <detail::fixed W, unsigned Selector>
detail::source<bool> animate(view_in<W, Selector> target, const typename stub::animatable_for<"">::type& what,
                             duration time, const easing& how = {});

}  // namespace crui
