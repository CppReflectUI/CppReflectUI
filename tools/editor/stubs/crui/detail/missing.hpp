#pragma once

// Editor stub of crui/detail/missing.hpp: the templates and functions of the opt-in headers,
// declared in the core, so that clangd names the header in the diagnostic of a file that uses
// one without it. A function's fallback returns stub::anything, so that the deleted call is the one
// error on its line. As in CppReflectUI, each opt-in stub specializes `included` and declares its
// template as a specialization that requires it.

#include <crui/detail/embedded.hpp>
#include <crui/detail/fixed_string.hpp>
#include <crui/detail/theme_styles.hpp>
#include <crui/match.hpp>
#include <crui/generated.hpp>
#include <crui/props.hpp>
#include <crui/stub.hpp>
#include <crui/tree.hpp>

#include <lvgl/lvgl.h>

#include <concepts>
#include <type_traits>

#include <cstddef>

namespace crui {

class display;

namespace detail {

template <fixed Header>
inline constexpr bool included = false;

template <class...>
inline constexpr bool header_missing = false;

// The condition of a function's fallback. It names the call's own template parameters, so that it is
// checked at the call: a condition that depends on nothing is worked out where the fallback is
// declared, before the header could say it was read, and Clang refuses the header's specialization.
template <fixed Header, class... Call>
concept not_read = !included<Header>;

template <class... T>
concept tree_nodes = (tree_node<T> && ...);

template <fixed... Widgets>
concept known_widgets = (known_widget<Widgets> && ...);

/// What crui::resolved_tokens takes: an embedded resolver document and a crui::token_files.
template <class Resolver>
concept resolver_document = std::is_bounded_array_v<std::remove_cvref_t<Resolver>> &&
                            std::same_as<std::remove_cv_t<std::remove_extent_t<std::remove_cvref_t<Resolver>>>, char>;

template <class Resolver, class Files>
concept resolver_arguments = resolver_document<Resolver> && std::is_class_v<std::remove_cvref_t<Files>>;

/// The inputs of a resolver document; crui/resolver.hpp gives the generated ones.
template <const auto& Resolver, bool = (resolver_document<decltype(Resolver)> && !not_read<"crui/resolver.hpp", decltype(Resolver)>)>
struct resolver_inputs_of {
  struct type {};
};

template <const auto& Resolver>
using resolver_inputs = resolver_inputs_of<Resolver>::type;

}  // namespace detail

template <class T, std::size_t N>
class list {
  static_assert(detail::header_missing<T>, "crui::list is in <crui/list.hpp>: add #include <crui/list.hpp>");
};

template <class... A>
  requires detail::not_read<"crui/list.hpp", A...>
stub::anything each(A&&...) = delete("crui::each is in <crui/list.hpp>: add #include <crui/list.hpp>");

template <class... A>
  requires detail::not_read<"crui/list.hpp", A...>
stub::anything each_visible(A&&...) = delete("crui::each_visible is in <crui/list.hpp>: add #include <crui/list.hpp>");

template <class E, class... X, class... A>
  requires detail::not_read<"crui/repeat.hpp", A...>
stub::anything for_each(A&&...) = delete("crui::for_each is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>");

template <const auto& Items, class... A>
  requires detail::not_read<"crui/repeat.hpp", A...>
stub::anything for_each(A&&...) = delete("crui::for_each is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>");

template <class T, class... A>
  requires detail::not_read<"crui/repeat.hpp", A...>
stub::anything for_each_field(A&&...) = delete("crui::for_each_field is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>");

template <class D = void>
  requires detail::not_read<"crui/theme.hpp", D>
theme_styles theme(const stub::theme_spec&) = delete("crui::theme is in <crui/theme.hpp>: add #include <crui/theme.hpp>");

template <detail::fixed Paths, class D = override>
inline constexpr auto look = [] {
  static_assert(detail::header_missing<D>, "crui::look is in <crui/look.hpp>: add #include <crui/look.hpp>");
  return 0;
}();

template <const auto& Resolver, const auto& Files, detail::resolver_inputs<Resolver> In = {}>
  requires detail::resolver_arguments<decltype(Resolver), decltype(Files)>
inline constexpr auto resolved_tokens = [] {
  static_assert(detail::header_missing<decltype(Files)>,
                "crui::resolved_tokens is in <crui/resolver.hpp>: add #include <crui/resolver.hpp>");
  return 0;
}();

template <detail::fixed Paths, class D = override>
inline constexpr auto mode_look = [] {
  static_assert(detail::header_missing<D>, "crui::mode_look is in <crui/mode_look.hpp>: add #include <crui/mode_look.hpp>");
  return 0;
}();

namespace detail {
using color_function = lv_color_t (*)(lv_color_t);
template <color_function... Rules>
concept at_most_one_color_rule = sizeof...(Rules) <= 1;
}  // namespace detail

template <const auto& File, detail::color_function... Rules>
  requires detail::embedded_bytes<decltype(File)> && detail::at_most_one_color_rule<Rules...>
inline constexpr const lv_image_dsc_t* image_file = [] {
  static_assert(detail::header_missing<decltype(File)>, "crui::image_file is in <crui/image.hpp>: add #include <crui/image.hpp>");
  return static_cast<const lv_image_dsc_t*>(nullptr);
}();

template <const auto& File>
  requires detail::embedded_bytes<decltype(File)>
inline constexpr const lv_image_dsc_t* mask_file = [] {
  static_assert(detail::header_missing<decltype(File)>, "crui::mask_file is in <crui/image.hpp>: add #include <crui/image.hpp>");
  return static_cast<const lv_image_dsc_t*>(nullptr);
}();

template <detail::fixed Name>
inline constexpr const lv_image_dsc_t* image_of = [] {
  static_assert(detail::header_missing<decltype(Name)>, "crui::image_of is in <crui/image.hpp>: add #include <crui/image.hpp>");
  return static_cast<const lv_image_dsc_t*>(nullptr);
}();

template <const auto& File>
  requires detail::embedded_bytes<decltype(File)>
inline constexpr const lv_image_dsc_t* encoded_image = [] {
  static_assert(detail::header_missing<decltype(File)>,
                "crui::encoded_image is in <crui/encoded_image.hpp>: add #include <crui/encoded_image.hpp>");
  return static_cast<const lv_image_dsc_t*>(nullptr);
}();

template <detail::fixed... Widgets>
  requires detail::known_widgets<Widgets...>
class runtime {
  static_assert(detail::header_missing<decltype(Widgets)...>,
                "crui::runtime is in <crui/runtime.hpp>: add #include <crui/runtime.hpp>");
};

template <const auto&... Trees>
  requires detail::tree_nodes<decltype(Trees)...>
class one_of {
  static_assert(detail::header_missing<decltype(Trees)...>, "crui::one_of is in <crui/one_of.hpp>: add #include <crui/one_of.hpp>");
};

/// The largest queue of a pointer.
inline constexpr std::size_t most_pointer_samples = 256;

namespace detail {
template <std::size_t Capacity>
concept pointer_capacity = Capacity <= most_pointer_samples;
}  // namespace detail

template <std::size_t Capacity = 16>
  requires detail::pointer_capacity<Capacity>
class pointer {
  static_assert(detail::header_missing<decltype(Capacity)>, "crui::pointer is in <crui/pointer.hpp>: add #include <crui/pointer.hpp>");

 public:
  explicit pointer(display&) {}
};

// crui/touch.hpp
namespace detail {
template <std::size_t Capacity>
concept touch_capacity = Capacity > 0 && Capacity <= most_pointer_samples;
}  // namespace detail

template <std::size_t Capacity = 16>
  requires detail::touch_capacity<Capacity>
class touch {
  static_assert(detail::header_missing<decltype(Capacity)>, "crui::touch is in <crui/touch.hpp>: add #include <crui/touch.hpp>");

 public:
  explicit touch(display&) {}
};

// crui/painted.hpp
template <class F, class... States>
  requires detail::not_read<"crui/painted.hpp", F, States...>
stub::anything painted(F, const States&...) = delete("crui::painted is in <crui/painted.hpp>: add #include <crui/painted.hpp>");

// crui/collage.hpp
namespace detail {
template <std::size_t N>
concept collage_slots = N > 0;
template <std::size_t N>
concept line_points = N >= 2;
}  // namespace detail

template <std::size_t N>
  requires detail::collage_slots<N>
class collage_pictures {
  static_assert(detail::header_missing<decltype(N)>, "crui::collage_pictures is in <crui/collage.hpp>: add #include <crui/collage.hpp>");
};
template <std::size_t N>
  requires detail::line_points<N>
class collage_line {
  static_assert(detail::header_missing<decltype(N)>, "crui::collage_line is in <crui/collage.hpp>: add #include <crui/collage.hpp>");
};

template <class... A>
  requires detail::not_read<"crui/collage.hpp", A...>
stub::anything collage(A&&...) = delete("crui::collage is in <crui/collage.hpp>: add #include <crui/collage.hpp>");

// crui/pixels.hpp
namespace detail {
inline constexpr int most_pixels_a_side = 65'535;
template <int Width, int Height>
concept pixel_size = Width > 0 && Height > 0 && Width <= most_pixels_a_side && Height <= most_pixels_a_side;
}  // namespace detail

template <int Width, int Height>
  requires detail::pixel_size<Width, Height>
struct pixel_room {
  static_assert(detail::header_missing<decltype(Width)>, "crui::pixel_room is in <crui/pixels.hpp>: add #include <crui/pixels.hpp>");
};

template <int Width, int Height>
  requires detail::pixel_size<Width, Height>
class pixels {
  static_assert(detail::header_missing<decltype(Width)>, "crui::pixels is in <crui/pixels.hpp>: add #include <crui/pixels.hpp>");
};

// crui/encoder.hpp
/// The largest queue of an encoder.
inline constexpr std::size_t most_encoder_samples = 64;

namespace detail {
template <std::size_t Capacity>
concept encoder_capacity = Capacity > 0 && Capacity <= most_encoder_samples;
}  // namespace detail

template <std::size_t Capacity = 8>
  requires detail::encoder_capacity<Capacity>
class encoder {
  static_assert(detail::header_missing<decltype(Capacity)>, "crui::encoder is in <crui/encoder.hpp>: add #include <crui/encoder.hpp>");

 public:
  explicit encoder(display&) {}
};

template <class... A>
  requires detail::not_read<"crui/encoder.hpp", A...>
stub::anything turned(A&&...) = delete("crui::turned is in <crui/encoder.hpp>: add #include <crui/encoder.hpp>");

// crui/gesture.hpp
template <swipe... Wanted, class... A>
  requires detail::not_read<"crui/gesture.hpp", A...>
stub::anything swiped(A&&...) = delete("crui::swiped is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>");

template <class... A>
  requires detail::not_read<"crui/gesture.hpp", A...>
stub::anything hold(A&&...) = delete("crui::hold is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>");

template <class... A>
  requires detail::not_read<"crui/gesture.hpp", A...>
stub::anything dragged(A&&...) = delete("crui::dragged is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>");

// crui/keep.hpp
template <class S>
class keeper {
  static_assert(detail::header_missing<S>, "crui::keeper is in <crui/keep.hpp>: add #include <crui/keep.hpp>");

 public:
  template <class Store>
  keeper(Store&, S&) {};
};

// crui/screen_rest.hpp
template <class O = override>
class screen_rest {
  static_assert(detail::header_missing<O>, "crui::screen_rest is in <crui/screen_rest.hpp>: add #include <crui/screen_rest.hpp>");
};

// crui/navigator.hpp
template <class E>
class navigator {
  static_assert(detail::header_missing<E>, "crui::navigator is in <crui/navigator.hpp>: add #include <crui/navigator.hpp>");

 public:
  constexpr explicit navigator(E) {}
};

template <class... A>
  requires detail::not_read<"crui/navigator.hpp", A...>
stub::anything swipe_from(A&&...) = delete("crui::swipe_from is in <crui/navigator.hpp>: add #include <crui/navigator.hpp>");

// crui/shown.hpp
namespace detail {
template <class Pattern, class T>
struct tree_arm {
  static_assert(header_missing<T>, "crui::is<...>(tree) is an arm of crui::shown, in <crui/shown.hpp>: add #include <crui/shown.hpp>");
};
}  // namespace detail

template <class... A>
  requires detail::not_read<"crui/shown.hpp", A...>
stub::anything shown(A&&...) = delete("crui::shown is in <crui/shown.hpp>: add #include <crui/shown.hpp>");

template <class... A>
  requires detail::not_read<"crui/shown.hpp", A...>
stub::anything when(A&&...) = delete("crui::when is in <crui/shown.hpp>: add #include <crui/shown.hpp>");

}  // namespace crui
