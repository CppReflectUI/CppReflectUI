#pragma once

#include <lv/detail/api.hpp>
#include <lv/detail/fixed_string.hpp>
#include <lv/event.hpp>
#include <lv/events.hpp>
#include <lv/props.hpp>

#include <concepts>
#include <cstring>
#include <type_traits>
#include <utility>

namespace lv {

template <detail::fixed W>
class view;

using obj = view<"obj">;

namespace detail {

template <class T>
inline constexpr bool is_view = false;
template <fixed W>
inline constexpr bool is_view<view<W>> = true;

}  // namespace detail

// A view of some widget: lv::view<"label">, lv::obj. Where a part takes a widget.
template <class T>
concept view_value = detail::is_view<T>;

// Something that handles an event: a function, or a lambda, that takes an lv::event or
// nothing. What view.on<>() takes and what a part passes on to `.on_clicked`.
template <class F>
concept event_handler = std::invocable<F&, event> || std::invocable<F&>;

namespace detail {

template <class F>
concept stateless = std::is_empty_v<F> && std::default_initializable<F>;

// A handler whose state fits in LVGL's user_data pointer, so nothing is allocated.
template <class F>
concept pointer_sized = std::is_trivially_copyable_v<F> &&
                        std::is_trivially_destructible_v<F> && sizeof(F) <= sizeof(void*);

// The unit type of what `getter` returns, or a null reflection when it returns
// LVGL's plain value. Only an angle has one: a plain number would not say whether
// it is degrees or tenths of a degree. D only delays reading LVGL's doc comments.
template <class D = void>
consteval std::meta::info getter_unit(std::meta::info getter) {
  const auto t = std::meta::remove_cv(std::meta::dealias(std::meta::return_type_of(getter)));
  // The property is what follows "_get_": the widget's own name says nothing.
  auto prop = std::meta::identifier_of(getter);
  while (!prop.empty() && !prop.starts_with("_get_")) prop.remove_prefix(1);
  if (!std::meta::is_integral_type(t) || t == ^^bool || !is_angle_name(prop, {})) return {};
  return angle_type_of<D>(getter);
}

// What a getter returned, in its unit type if it has one.
template <std::meta::info Getter, class R>
constexpr auto with_unit(R value) {
  constexpr auto unit = getter_unit<>(Getter);
  if constexpr (unit != std::meta::info{})
    return typename[:unit:]{static_cast<std::int32_t>(value)};
  else
    return value;
}

template <class F>
void call(F& f, lv_event_t* e) {
  if constexpr (std::invocable<F&, event>)
    f(event{e});
  else
    f();
}

}  // namespace detail

// A non-owning, pointer-sized view of an LVGL widget. Copy it freely.
// It never deletes the widget: see lv::owned for that.
template <detail::fixed W>
class view {
  lv_obj_t* p_ = nullptr;

 public:
  static constexpr std::string_view kind = W.sv();

  constexpr view() = default;
  constexpr explicit view(lv_obj_t* p) : p_(p) {}

  // Every widget is an obj.
  constexpr operator view<"obj">() const
    requires(W.sv() != "obj")
  {
    return view<"obj">{p_};
  }

  constexpr lv_obj_t* raw() const { return p_; }
  constexpr explicit operator bool() const { return p_ != nullptr; }
  friend constexpr bool operator==(view, view) = default;

  // Creates the widget as a child of `parent`. The parent owns it.
  static view create(view<"obj"> parent)
    pre(parent.raw() != nullptr)
  {
    return view{[:detail::resolve_create(W.sv()):](parent.raw())};
  }

  // The events of this widget, by name: co_await button.next().clicked.
  template <class D = void>
  auto next() const {
    return detail::make_events<D>(p_);
  }

  // Creates a child of this widget.
  template <detail::fixed C>
  view<C> add() const {
    return view<C>::create(view<"obj">{p_});
  }

  // set({.value = 0}) applies typed properties, written in place: see lv::props. A style
  // in it is a named style, a look, or lv::style({...}): set() holds styles by reference, so
  // that its argument stays small on the stack (detail::set_props).
  template <class Self, class D = void>
  Self set(this Self self, detail::set_props<W, D>&& p)
    pre(self.raw() != nullptr)
  {
    detail::apply_set_props<W, D>(self.raw(), p);
    return self;
  }
  template <class Self, class D = void>
  Self set(this Self self, const detail::set_props<W, D>& p) = delete(
      "lv: pass the properties in place: view.set({...}). A prepared set of properties is a "
      "function that calls set().");
  // Chosen only when the properties above do not fit: an inline style, or a named lv::props.
  // The pack makes these less specialized, so the overloads above win whenever they fit.
  template <class Self, class D = void, class... None>
  Self set(this Self self, detail::lazy_props<W, D>&& p, None...) = delete(
      "lv: a style in set() is made with lv::style({...}): view.set({.style = lv::style({.radius = ...})}).");
  template <class Self, class D = void, class... None>
  Self set(this Self self, const detail::lazy_props<W, D>& p, None...) = delete(
      "lv: pass the properties in place: view.set({...}). A prepared set of properties is a "
      "function that calls set().");

  // set<"value", "range">(60, {0, 240}): the named properties, each written as in set({...}) and applied in the order
  // set({...}) applies them. It links the setters it names; set({...}) links every setter of the widget.
  template <detail::fixed... P, class Self, class D = void>
    requires(sizeof...(P) >= 2)
  Self set(this Self self, const detail::set_member_t<W, D, P>&... values)
    pre(self.raw() != nullptr)
  {
    detail::apply_named<W, D, P...>(self.raw(), values...);
    return self;
  }

  // The untyped escape hatch, for anything props does not cover:
  // set<"text">("Speed") calls lv_label_set_text, or lv_obj_set_* as a fallback.
  template <detail::fixed P, class Self, class... A>
    requires requires(lv_obj_t* o, A&&... a) {
      [:detail::resolve(W.sv(), "set", P.sv()):](o, std::forward<A>(a)...);
    }
  Self set(this Self self, A&&... a)
    pre(self.raw() != nullptr)
  {
    [:detail::resolve(W.sv(), "set", P.sv()):](self.raw(), std::forward<A>(a)...);
    return self;
  }

  // get<"text">() calls lv_label_get_text, or lv_obj_get_* as a fallback. It returns
  // what LVGL returns, except for an angle: get<"rotation">() is an lv::angle for an
  // arc and lv::decidegrees for an image, so that it compares with 90 * lv::deg.
  template <detail::fixed P, class... A>
    requires requires(lv_obj_t* o, A&&... a) {
      [:detail::resolve(W.sv(), "get", P.sv()):](o, std::forward<A>(a)...);
    }
  auto get(A&&... a) const {
    // A deduced return type with pre() crashes GCC 16.2, so the check is in the body.
    contract_assert(p_ != nullptr);
    constexpr auto getter = detail::resolve(W.sv(), "get", P.sv());
    return detail::with_unit<getter>([:getter:](p_, std::forward<A>(a)...));
  }

  // on<LV_EVENT_CLICKED>(handler). The handler takes lv::event or nothing.
  // It may capture nothing, or one pointer-sized trivially copyable value.
  template <lv_event_code_t Code, class Self, event_handler F>
  Self on(this Self self, F f)
    pre(self.raw() != nullptr)
  {
    if constexpr (detail::stateless<F>) {
      lv_obj_add_event_cb(
          self.raw(),
          [](lv_event_t* e) {
            F h{};
            detail::call(h, e);
          },
          Code, nullptr);
    } else if constexpr (detail::pointer_sized<F>) {
      void* state = nullptr;
      std::memcpy(&state, &f, sizeof(F));
      lv_obj_add_event_cb(
          self.raw(),
          [](lv_event_t* e) {
            void* stored = lv_event_get_user_data(e);
            alignas(F) unsigned char buf[sizeof(F)];
            std::memcpy(buf, &stored, sizeof(F));
            detail::call(*reinterpret_cast<F*>(buf), e);
          },
          Code, state);
    } else {
      static_assert(false,
                    "lv: an event handler may capture nothing, or one pointer-sized trivially "
                    "copyable value (for example one pointer or one view). Capture a pointer "
                    "to your state instead.");
    }
    return self;
  }
};

static_assert(sizeof(obj) == sizeof(void*));

}  // namespace lv
