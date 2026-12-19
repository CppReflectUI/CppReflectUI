#pragma once

// How a widget follows a state: the node that stands in the state's list of watchers, and
// the value of the state as the type a setter takes. A property (crui/props.hpp) and a style
// value (crui/style.hpp) follow a state the same way, so both read this file.

#include <crui/detail/source.hpp>
#include <crui/detail/watch.hpp>
#include <crui/units.hpp>
#include <crui/values.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>

namespace crui::detail {

// from_number(n, type): a whole number, as the type a setter takes. A state carries one
// in its subject, a field of a row (crui/list.hpp) in its own value. One overload per kind
// of type.
template <class T>
using as = std::type_identity<T>;

inline strict<bool> from_number(std::int32_t n, as<strict<bool>>) { return n != 0; }

template <class T>
  requires std::is_enum_v<T>
T from_number(std::int32_t n, as<T>) {
  return static_cast<T>(n);
}

inline length from_number(std::int32_t n, as<length>) { return length::px(n); }

template <class Axis>
along<Axis> from_number(std::int32_t n, as<along<Axis>>) {
  return length::px(n);
}

// An opacity follows a state of crui::percent, whose number is the percentage.
inline opa from_number(std::int32_t n, as<opa>) { return opa{percent{n}}; }

inline angle from_number(std::int32_t n, as<angle>) { return angle{n}; }

inline decidegrees from_number(std::int32_t n, as<decidegrees>) { return decidegrees{n}; }

inline duration from_number(std::int32_t n, as<duration>) {
  return duration{static_cast<std::uint32_t>(n)};
}

// A number for a setter that takes a unit unsigned. A negative number breaks the contract
// of nonnegative.
template <class U>
nonnegative<U> from_number(std::int32_t n, as<nonnegative<U>>) {
  return from_number(n, as<U>{});
}

// Anything else: built from the integer if it can be, such as strict<int>.
template <class T>
T from_number(std::int32_t n, as<T>) {
  if constexpr (std::constructible_from<T, std::int32_t>)
    return T{n};
  else
    return T{};  // no state type converts to T, so no binding to it can exist
}

// A property that follows a state: the widget, and what to ask the state. The nodes of one
// widget are a chain, so that LVGL keeps one handler for all of them.
struct bound_node : watch_node {
  lv_obj_t* widget = nullptr;
  const void* source = nullptr;
  source_ops_fn ops = nullptr;
  bound_node* next_of_widget = nullptr;
};

// from_source(node, type): the value of the state that a node follows, as the type a setter
// takes. A number is the usual case and costs one call that returns in a register.
inline lv_color_t from_source(const bound_node& n, as<lv_color_t>) { return n.ops().read(n.source).color; }

template <class T>
  requires std::is_pointer_v<T>
T from_source(const bound_node& n, as<T>) {
  return static_cast<T>(const_cast<void*>(n.ops().read(n.source).pointer));
}

template <class T>
T from_source(const bound_node& n, as<T>) {
  return from_number(n.ops().number(n.source), as<T>{});
}

// The widget goes: its watchers go with it. The event carries the first node of the widget's chain.
inline void drop_nodes(lv_event_t* e) {
  for (auto* n = static_cast<bound_node*>(lv_event_get_user_data(e)); n != nullptr;) {
    bound_node* next = n->next_of_widget;
    watch_list::remove(*n);
    lv_free(n);
    n = next;
  }
}

// The first node of a widget's chain, which its one handler carries. Null if nothing of the
// widget follows a state yet.
inline bound_node* first_node_of(lv_obj_t* o) {
  for (std::uint32_t i = 0, count = lv_obj_get_event_count(o); i < count; ++i) {
    lv_event_dsc_t* handler = lv_obj_get_event_dsc(o, i);
    if (lv_event_dsc_get_cb(handler) == &drop_nodes) return static_cast<bound_node*>(lv_event_dsc_get_user_data(handler));
  }
  return nullptr;
}

// Ties a node to its widget's end: behind the first node of the chain, or as the first with the
// widget's handler. False if LVGL has no memory for the handler.
inline bool tie_to_widget(lv_obj_t* o, bound_node& n) {
  if (bound_node* first = first_node_of(o); first != nullptr) {
    n.next_of_widget = first->next_of_widget;
    first->next_of_widget = &n;
    return true;
  }
  return lv_obj_add_event_cb(o, &drop_nodes, LV_EVENT_DELETE, &n) != nullptr;
}

// Makes the node of a binding, with `extra` bytes behind it. It is freed with the widget.
// Null if LVGL has no memory.
template <class Node>
Node* make_node(lv_obj_t* o, const void* source, source_ops_fn ops, void (*changed)(watch_node&),
                std::size_t extra = 0) {
  void* memory = lv_malloc(sizeof(Node) + extra);
  if (memory == nullptr) return nullptr;
  Node* n = ::new (memory) Node{};
  n->widget = o;
  n->source = source;
  n->ops = ops;
  n->changed = changed;
  if (!tie_to_widget(o, *n)) {
    lv_free(n);
    return nullptr;
  }
  return n;
}

// What does not depend on the property, so that one copy of it serves every property:
// makes the node of a binding, puts it in the state's list and shows the value at once.
// `show` is the function of the property that sets its value. Null if LVGL has no memory.
[[gnu::noinline]] inline bound_node* watch(lv_obj_t* o, const void* source, source_ops_fn ops,
                                           void (*show)(watch_node&)) {
  bound_node* node = make_node<bound_node>(o, source, ops, show);
  if (node == nullptr) return nullptr;
  ops().watchers(source).append(*node);
  show(*node);
  return node;
}

}  // namespace crui::detail
