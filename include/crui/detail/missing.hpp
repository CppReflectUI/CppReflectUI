#pragma once

// The templates and functions of CppReflectUI's opt-in headers, declared in the core so that a program
// that uses one without its header gets a compile error that names the header
// (docs/which-header.md):
//
//   error: static assertion failed: crui::list is in <crui/list.hpp>: add #include <crui/list.hpp>
//
// Each opt-in header says that it was read by specializing `included` for its name, and declares
// its template as a specialization that requires that: a program that includes the header never
// reaches what is here. A function's fallback requires that the header was not read, so it never
// takes a call that the real function refuses with a message of its own. A class that is no
// template (crui::scaled_font, crui::typeface, crui::pointer_feed) cannot be declared twice, so it has
// no fallback; the build's check of the includes names its header (cmake/check_includes.cmake).
//
// Every opt-in header includes this file first: a program may include crui/list.hpp before
// crui/crui.hpp.

#include <crui/config.hpp>
#include <crui/detail/embedded.hpp>
#include <crui/detail/fixed_string.hpp>
#include <crui/detail/theme_styles.hpp>
#include <crui/match.hpp>
#include <crui/tree.hpp>

#include <lvgl/lvgl.h>

#include <concepts>
#include <cstddef>
#include <string_view>
#include <type_traits>

namespace crui {

class display;

namespace detail {

// True once the opt-in header `Header` is read: the header specializes it.
template <fixed Header>
inline constexpr bool included = false;

// False, for a static_assert that fires only where its template is used.
template <class...>
inline constexpr bool header_missing = false;

// The condition of a function's fallback. It names the call's own template parameters, so that it is
// checked at the call: a condition that depends on nothing is worked out where the fallback is
// declared, before the header could say it was read, and Clang refuses the header's specialization.
template <fixed Header, class... Call>
concept not_read = !included<Header>;

// The constraints that the fallbacks and the real templates share: a constraint written twice is
// two constraints to the compiler, and the real template must be the more constrained one.
template <class... T>
concept tree_nodes = (tree_node<T> && ...);

// The header of each name declared below, for tools/reference/headers.cpp: reflection sees these
// declarations here, not the specializations in the headers. The program fails to compile for a
// name declared here and not listed.
struct fallback {
  std::string_view name;
  std::string_view header;
};
inline constexpr fallback fallbacks[] = {
    {"list"sv, "crui/list.hpp"sv},           {"each"sv, "crui/list.hpp"sv},
    {"each_visible"sv, "crui/list.hpp"sv},
    {"for_each"sv, "crui/repeat.hpp"sv},     {"for_each_field"sv, "crui/repeat.hpp"sv},
    {"theme"sv, "crui/theme.hpp"sv},         {"look"sv, "crui/look.hpp"sv},
    {"mode_look"sv, "crui/mode_look.hpp"sv},
    {"image_file"sv, "crui/image.hpp"sv},    {"mask_file"sv, "crui/image.hpp"sv},
    {"image_of"sv, "crui/image.hpp"sv},
    {"encoded_image"sv, "crui/encoded_image.hpp"sv},
    {"pixels"sv, "crui/pixels.hpp"sv},       {"pixel_room"sv, "crui/pixels.hpp"sv},
    {"painted"sv, "crui/painted.hpp"sv},
    {"collage"sv, "crui/collage.hpp"sv},         {"collage_pictures"sv, "crui/collage.hpp"sv},
    {"collage_line"sv, "crui/collage.hpp"sv},
    {"runtime"sv, "crui/runtime.hpp"sv},     {"one_of"sv, "crui/one_of.hpp"sv},
    {"pointer"sv, "crui/pointer.hpp"sv},     {"most_pointer_samples"sv, "crui/pointer.hpp"sv},
    {"touch"sv, "crui/touch.hpp"sv},
    {"shown"sv, "crui/shown.hpp"sv},         {"when"sv, "crui/shown.hpp"sv},
    {"keeper"sv, "crui/keep.hpp"sv},
    {"navigator"sv, "crui/navigator.hpp"sv}, {"swipe_from"sv, "crui/navigator.hpp"sv},
    {"screen_rest"sv, "crui/screen_rest.hpp"sv},
    {"swiped"sv, "crui/gesture.hpp"sv},      {"hold"sv, "crui/gesture.hpp"sv},
    {"dragged"sv, "crui/gesture.hpp"sv},
    {"encoder"sv, "crui/encoder.hpp"sv},     {"turned"sv, "crui/encoder.hpp"sv},
    {"most_encoder_samples"sv, "crui/encoder.hpp"sv},
    {"resolved_tokens"sv, "crui/resolver.hpp"sv},
};

// What crui::resolved_tokens takes: an embedded resolver document and a crui::token_files. Shared by the fallback and
// the real template.
template <class Resolver>
concept resolver_document = std::is_bounded_array_v<std::remove_cvref_t<Resolver>> &&
                            std::same_as<std::remove_cv_t<std::remove_extent_t<std::remove_cvref_t<Resolver>>>, char>;

template <class Resolver, class Files>
concept resolver_arguments = resolver_document<Resolver> && std::is_class_v<std::remove_cvref_t<Files>>;

// The inputs of a resolver document: a context for each modifier, made by crui/resolver.hpp. Without the header,
// or for what is no document, it is an empty struct, so that a call reaches the fallback's message or the
// constraint, before anything reads the document.
template <const auto& Resolver, bool = (resolver_document<decltype(Resolver)> && !not_read<"crui/resolver.hpp", decltype(Resolver)>)>
struct resolver_inputs_of {
  struct type {};
};

template <const auto& Resolver>
using resolver_inputs = resolver_inputs_of<Resolver>::type;

// What crui::theme's fallback takes: a type that no braced list of a theme converts to.
struct needs_theme_header {};

}  // namespace detail

// crui/list.hpp
template <class T, std::size_t N>
class list {
  static_assert(detail::header_missing<T>, "crui::list is in <crui/list.hpp>: add #include <crui/list.hpp>");
};

template <class... A>
  requires detail::not_read<"crui/list.hpp", A...>
void each(A&&...) = delete("crui::each is in <crui/list.hpp>: add #include <crui/list.hpp>");

template <class... A>
  requires detail::not_read<"crui/list.hpp", A...>
void each_visible(A&&...) = delete("crui::each_visible is in <crui/list.hpp>: add #include <crui/list.hpp>");

// crui/repeat.hpp
template <class E, class... X, class... A>
  requires detail::not_read<"crui/repeat.hpp", A...>
void for_each(A&&...) = delete("crui::for_each is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>");

template <const auto& Items, class... A>
  requires detail::not_read<"crui/repeat.hpp", A...>
void for_each(A&&...) = delete("crui::for_each is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>");

template <class T, class... A>
  requires detail::not_read<"crui/repeat.hpp", A...>
void for_each_field(A&&...) = delete("crui::for_each_field is in <crui/repeat.hpp>: add #include <crui/repeat.hpp>");

// crui/theme.hpp
template <class D = void>
  requires detail::not_read<"crui/theme.hpp", D>
theme_styles theme(detail::needs_theme_header) = delete("crui::theme is in <crui/theme.hpp>: add #include <crui/theme.hpp>");

// crui/gesture.hpp
template <swipe... Wanted, class... A>
  requires detail::not_read<"crui/gesture.hpp", A...>
void swiped(A&&...) = delete("crui::swiped is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>");

template <class... A>
  requires detail::not_read<"crui/gesture.hpp", A...>
void hold(A&&...) = delete("crui::hold is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>");

template <class... A>
  requires detail::not_read<"crui/gesture.hpp", A...>
void dragged(A&&...) = delete("crui::dragged is in <crui/gesture.hpp>: add #include <crui/gesture.hpp>");

// crui/encoder.hpp
template <class... A>
  requires detail::not_read<"crui/encoder.hpp", A...>
void turned(A&&...) = delete("crui::turned is in <crui/encoder.hpp>: add #include <crui/encoder.hpp>");

// crui/look.hpp
template <detail::fixed Paths, class D = override>
inline constexpr auto look = [] {
  static_assert(detail::header_missing<D>, "crui::look is in <crui/look.hpp>: add #include <crui/look.hpp>");
  return 0;
}();

// crui/resolver.hpp
template <const auto& Resolver, const auto& Files, detail::resolver_inputs<Resolver> In = {}>
  requires detail::resolver_arguments<decltype(Resolver), decltype(Files)>
inline constexpr auto resolved_tokens = [] {
  static_assert(detail::header_missing<decltype(Files)>,
                "crui::resolved_tokens is in <crui/resolver.hpp>: add #include <crui/resolver.hpp>");
  return 0;
}();

// crui/mode_look.hpp
template <detail::fixed Paths, class D = override>
inline constexpr auto mode_look = [] {
  static_assert(detail::header_missing<D>, "crui::mode_look is in <crui/mode_look.hpp>: add #include <crui/mode_look.hpp>");
  return 0;
}();

// crui/image.hpp
namespace detail {
// What crui/color_rule.hpp names crui::color_rule.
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

// crui/encoded_image.hpp
template <const auto& File>
  requires detail::embedded_bytes<decltype(File)>
inline constexpr const lv_image_dsc_t* encoded_image = [] {
  static_assert(detail::header_missing<decltype(File)>,
                "crui::encoded_image is in <crui/encoded_image.hpp>: add #include <crui/encoded_image.hpp>");
  return static_cast<const lv_image_dsc_t*>(nullptr);
}();

// crui/runtime.hpp
template <detail::fixed... Widgets>
class runtime {
  static_assert(detail::header_missing<decltype(Widgets)...>,
                "crui::runtime is in <crui/runtime.hpp>: add #include <crui/runtime.hpp>");
};

// crui/one_of.hpp
template <const auto&... Trees>
  requires detail::tree_nodes<decltype(Trees)...>
class one_of {
  static_assert(detail::header_missing<decltype(Trees)...>, "crui::one_of is in <crui/one_of.hpp>: add #include <crui/one_of.hpp>");
};

// crui/shown.hpp
template <class... A>
  requires detail::not_read<"crui/shown.hpp", A...>
void shown(A&&...) = delete("crui::shown is in <crui/shown.hpp>: add #include <crui/shown.hpp>");

template <class... A>
  requires detail::not_read<"crui/shown.hpp", A...>
void when(A&&...) = delete("crui::when is in <crui/shown.hpp>: add #include <crui/shown.hpp>");

namespace detail {
// crui::is<...>(tree) and crui::otherwise(tree), the arms of crui::shown (crui/match.hpp).
template <class Pattern, class T>
struct tree_arm {
  static_assert(header_missing<T>, "crui::is<...>(tree) is an arm of crui::shown, in <crui/shown.hpp>: add #include <crui/shown.hpp>");
};
}  // namespace detail

// crui/keep.hpp
template <class S>
class keeper {
  static_assert(detail::header_missing<S>, "crui::keeper is in <crui/keep.hpp>: add #include <crui/keep.hpp>");

 public:
  template <class Store>
  keeper(Store&, S&);
};

// crui/navigator.hpp
template <class E>
class navigator {
  static_assert(detail::header_missing<E>, "crui::navigator is in <crui/navigator.hpp>: add #include <crui/navigator.hpp>");

 public:
  constexpr explicit navigator(E);
};

template <class... A>
  requires detail::not_read<"crui/navigator.hpp", A...>
void swipe_from(A&&...) = delete("crui::swipe_from is in <crui/navigator.hpp>: add #include <crui/navigator.hpp>");

// crui/screen_rest.hpp
template <class O = override>
class screen_rest {
  static_assert(detail::header_missing<O>, "crui::screen_rest is in <crui/screen_rest.hpp>: add #include <crui/screen_rest.hpp>");
};

// crui/pointer.hpp
inline constexpr std::size_t most_pointer_samples = 256;

namespace detail {
template <std::size_t Capacity>
concept pointer_capacity = Capacity <= most_pointer_samples;
}  // namespace detail

template <std::size_t Capacity = 16>
  requires detail::pointer_capacity<Capacity>
class pointer {
  static_assert(detail::header_missing<std::integral_constant<std::size_t, Capacity>>,
                "crui::pointer is in <crui/pointer.hpp>: add #include <crui/pointer.hpp>");

 public:
  explicit pointer(display&);
  pointer(display&&) = delete("the pointer keeps a pointer to its display: declare the display first, then the pointer");
};

// crui/touch.hpp
namespace detail {
template <std::size_t Capacity>
concept touch_capacity = Capacity > 0 && Capacity <= most_pointer_samples;
}  // namespace detail

template <std::size_t Capacity = 16>
  requires detail::touch_capacity<Capacity>
class touch {
  static_assert(detail::header_missing<std::integral_constant<std::size_t, Capacity>>,
                "crui::touch is in <crui/touch.hpp>: add #include <crui/touch.hpp>");

 public:
  explicit touch(display&);
  touch(display&&) = delete("the touch keeps a pointer to its display: declare the display first, then the touch");
};

// crui/pixels.hpp
namespace detail {
// LVGL keeps the width and the height of a picture in 16 bits each.
inline constexpr int most_pixels_a_side = 65'535;
template <int Width, int Height>
concept pixel_size = Width > 0 && Height > 0 && Width <= most_pixels_a_side && Height <= most_pixels_a_side;
}  // namespace detail

template <int Width, int Height>
  requires detail::pixel_size<Width, Height>
struct pixel_room {
  static_assert(detail::header_missing<std::integral_constant<int, Width>>,
                "crui::pixel_room is in <crui/pixels.hpp>: add #include <crui/pixels.hpp>");
};

template <int Width, int Height>
  requires detail::pixel_size<Width, Height>
class pixels {
  static_assert(detail::header_missing<std::integral_constant<int, Width>>,
                "crui::pixels is in <crui/pixels.hpp>: add #include <crui/pixels.hpp>");
};

// crui/painted.hpp
template <class F, class... States>
  requires detail::not_read<"crui/painted.hpp", F, States...>
void painted(F, const States&...) {
  static_assert(detail::header_missing<F>, "crui::painted is in <crui/painted.hpp>: add #include <crui/painted.hpp>");
}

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
  static_assert(detail::header_missing<std::integral_constant<std::size_t, N>>,
                "crui::collage_pictures is in <crui/collage.hpp>: add #include <crui/collage.hpp>");
};

template <std::size_t N>
  requires detail::line_points<N>
class collage_line {
  static_assert(detail::header_missing<std::integral_constant<std::size_t, N>>,
                "crui::collage_line is in <crui/collage.hpp>: add #include <crui/collage.hpp>");
};

template <class... A>
  requires detail::not_read<"crui/collage.hpp", A...>
void collage(A&&...) = delete("crui::collage is in <crui/collage.hpp>: add #include <crui/collage.hpp>");

// crui/encoder.hpp
// The largest queue of an encoder: LVGL takes a queue in one read, sample after sample.
inline constexpr std::size_t most_encoder_samples = 64;

namespace detail {
template <std::size_t Capacity>
concept encoder_capacity = Capacity > 0 && Capacity <= most_encoder_samples;
}  // namespace detail

template <std::size_t Capacity = 8>
  requires detail::encoder_capacity<Capacity>
class encoder {
  static_assert(detail::header_missing<std::integral_constant<std::size_t, Capacity>>,
                "crui::encoder is in <crui/encoder.hpp>: add #include <crui/encoder.hpp>");

 public:
  explicit encoder(display&);
  encoder(display&&) = delete("the encoder keeps a pointer to its display: declare the display first, then the encoder");
};

}  // namespace crui
