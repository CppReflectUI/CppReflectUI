#pragma once

// The templates and functions of CppReflectUI's opt-in headers, declared in the core so that a program
// that uses one without its header gets a compile error that names the header
// (docs/which-header.md):
//
//   error: static assertion failed: lv::list is in <lv/list.hpp>: add #include <lv/list.hpp>
//
// Each opt-in header says that it was read by specializing `included` for its name, and declares
// its template as a specialization that requires that: a program that includes the header never
// reaches what is here. A function's fallback requires that the header was not read, so it never
// takes a call that the real function refuses with a message of its own. A class that is no
// template (lv::scaled_font, lv::typeface, lv::pointer_feed) cannot be declared twice, so it has
// no fallback; the build's check of the includes names its header (cmake/check_includes.cmake).
//
// Every opt-in header includes this file first: a program may include lv/list.hpp before
// lv/lv.hpp.

#include <lv/config.hpp>
#include <lv/detail/embedded.hpp>
#include <lv/detail/fixed_string.hpp>
#include <lv/detail/theme_styles.hpp>
#include <lv/match.hpp>
#include <lv/tree.hpp>

#include <lvgl/lvgl.h>

#include <concepts>
#include <cstddef>
#include <string_view>
#include <type_traits>

namespace lv {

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
    {"list"sv, "lv/list.hpp"sv},           {"each"sv, "lv/list.hpp"sv},
    {"for_each"sv, "lv/repeat.hpp"sv},     {"for_each_field"sv, "lv/repeat.hpp"sv},
    {"theme"sv, "lv/theme.hpp"sv},         {"look"sv, "lv/look.hpp"sv},
    {"mode_look"sv, "lv/mode_look.hpp"sv},
    {"image_file"sv, "lv/image.hpp"sv},    {"mask_file"sv, "lv/image.hpp"sv},
    {"image_of"sv, "lv/image.hpp"sv},
    {"encoded_image"sv, "lv/encoded_image.hpp"sv},
    {"runtime"sv, "lv/runtime.hpp"sv},     {"one_of"sv, "lv/one_of.hpp"sv},
    {"pointer"sv, "lv/pointer.hpp"sv},     {"most_pointer_samples"sv, "lv/pointer.hpp"sv},
    {"shown"sv, "lv/shown.hpp"sv},         {"when"sv, "lv/shown.hpp"sv},
    {"swiped"sv, "lv/gesture.hpp"sv},      {"hold"sv, "lv/gesture.hpp"sv},
    {"resolved_tokens"sv, "lv/resolver.hpp"sv},
};

// What lv::resolved_tokens takes: an embedded resolver document and an lv::token_files. Shared by the fallback and
// the real template.
template <class Resolver>
concept resolver_document = std::is_bounded_array_v<std::remove_cvref_t<Resolver>> &&
                            std::same_as<std::remove_cv_t<std::remove_extent_t<std::remove_cvref_t<Resolver>>>, char>;

template <class Resolver, class Files>
concept resolver_arguments = resolver_document<Resolver> && std::is_class_v<std::remove_cvref_t<Files>>;

// The inputs of a resolver document: a context for each modifier, made by lv/resolver.hpp. Without the header,
// or for what is no document, it is an empty struct, so that a call reaches the fallback's message or the
// constraint, before anything reads the document.
template <const auto& Resolver, bool = (resolver_document<decltype(Resolver)> && !not_read<"lv/resolver.hpp", decltype(Resolver)>)>
struct resolver_inputs_of {
  struct type {};
};

template <const auto& Resolver>
using resolver_inputs = resolver_inputs_of<Resolver>::type;

// What lv::theme's fallback takes: a type that no braced list of a theme converts to.
struct needs_theme_header {};

}  // namespace detail

// lv/list.hpp
template <class T, std::size_t N>
class list {
  static_assert(detail::header_missing<T>, "lv::list is in <lv/list.hpp>: add #include <lv/list.hpp>");
};

template <class... A>
  requires detail::not_read<"lv/list.hpp", A...>
void each(A&&...) = delete("lv::each is in <lv/list.hpp>: add #include <lv/list.hpp>");

// lv/repeat.hpp
template <class E, class... X, class... A>
  requires detail::not_read<"lv/repeat.hpp", A...>
void for_each(A&&...) = delete("lv::for_each is in <lv/repeat.hpp>: add #include <lv/repeat.hpp>");

template <const auto& Items, class... A>
  requires detail::not_read<"lv/repeat.hpp", A...>
void for_each(A&&...) = delete("lv::for_each is in <lv/repeat.hpp>: add #include <lv/repeat.hpp>");

template <class T, class... A>
  requires detail::not_read<"lv/repeat.hpp", A...>
void for_each_field(A&&...) = delete("lv::for_each_field is in <lv/repeat.hpp>: add #include <lv/repeat.hpp>");

// lv/theme.hpp
template <class D = void>
  requires detail::not_read<"lv/theme.hpp", D>
theme_styles theme(detail::needs_theme_header) = delete("lv::theme is in <lv/theme.hpp>: add #include <lv/theme.hpp>");

// lv/gesture.hpp
template <swipe... Wanted, class... A>
  requires detail::not_read<"lv/gesture.hpp", A...>
void swiped(A&&...) = delete("lv::swiped is in <lv/gesture.hpp>: add #include <lv/gesture.hpp>");

template <class... A>
  requires detail::not_read<"lv/gesture.hpp", A...>
void hold(A&&...) = delete("lv::hold is in <lv/gesture.hpp>: add #include <lv/gesture.hpp>");

// lv/look.hpp
template <detail::fixed Paths, class D = override>
inline constexpr auto look = [] {
  static_assert(detail::header_missing<D>, "lv::look is in <lv/look.hpp>: add #include <lv/look.hpp>");
  return 0;
}();

// lv/resolver.hpp
template <const auto& Resolver, const auto& Files, detail::resolver_inputs<Resolver> In = {}>
  requires detail::resolver_arguments<decltype(Resolver), decltype(Files)>
inline constexpr auto resolved_tokens = [] {
  static_assert(detail::header_missing<decltype(Files)>,
                "lv::resolved_tokens is in <lv/resolver.hpp>: add #include <lv/resolver.hpp>");
  return 0;
}();

// lv/mode_look.hpp
template <detail::fixed Paths, class D = override>
inline constexpr auto mode_look = [] {
  static_assert(detail::header_missing<D>, "lv::mode_look is in <lv/mode_look.hpp>: add #include <lv/mode_look.hpp>");
  return 0;
}();

// lv/image.hpp
template <const auto& File>
  requires detail::embedded_bytes<decltype(File)>
inline constexpr const lv_image_dsc_t* image_file = [] {
  static_assert(detail::header_missing<decltype(File)>, "lv::image_file is in <lv/image.hpp>: add #include <lv/image.hpp>");
  return static_cast<const lv_image_dsc_t*>(nullptr);
}();

template <const auto& File>
  requires detail::embedded_bytes<decltype(File)>
inline constexpr const lv_image_dsc_t* mask_file = [] {
  static_assert(detail::header_missing<decltype(File)>, "lv::mask_file is in <lv/image.hpp>: add #include <lv/image.hpp>");
  return static_cast<const lv_image_dsc_t*>(nullptr);
}();

template <detail::fixed Name>
inline constexpr const lv_image_dsc_t* image_of = [] {
  static_assert(detail::header_missing<decltype(Name)>, "lv::image_of is in <lv/image.hpp>: add #include <lv/image.hpp>");
  return static_cast<const lv_image_dsc_t*>(nullptr);
}();

// lv/encoded_image.hpp
template <const auto& File>
  requires detail::embedded_bytes<decltype(File)>
inline constexpr const lv_image_dsc_t* encoded_image = [] {
  static_assert(detail::header_missing<decltype(File)>,
                "lv::encoded_image is in <lv/encoded_image.hpp>: add #include <lv/encoded_image.hpp>");
  return static_cast<const lv_image_dsc_t*>(nullptr);
}();

// lv/runtime.hpp
template <detail::fixed... Widgets>
class runtime {
  static_assert(detail::header_missing<decltype(Widgets)...>,
                "lv::runtime is in <lv/runtime.hpp>: add #include <lv/runtime.hpp>");
};

// lv/one_of.hpp
template <const auto&... Trees>
  requires detail::tree_nodes<decltype(Trees)...>
class one_of {
  static_assert(detail::header_missing<decltype(Trees)...>, "lv::one_of is in <lv/one_of.hpp>: add #include <lv/one_of.hpp>");
};

// lv/shown.hpp
template <class... A>
  requires detail::not_read<"lv/shown.hpp", A...>
void shown(A&&...) = delete("lv::shown is in <lv/shown.hpp>: add #include <lv/shown.hpp>");

template <class... A>
  requires detail::not_read<"lv/shown.hpp", A...>
void when(A&&...) = delete("lv::when is in <lv/shown.hpp>: add #include <lv/shown.hpp>");

namespace detail {
// lv::is<...>(tree) and lv::otherwise(tree), the arms of lv::shown (lv/match.hpp).
template <class Pattern, class T>
struct tree_arm {
  static_assert(header_missing<T>, "lv::is<...>(tree) is an arm of lv::shown, in <lv/shown.hpp>: add #include <lv/shown.hpp>");
};
}  // namespace detail

// lv/pointer.hpp
inline constexpr std::size_t most_pointer_samples = 256;

namespace detail {
template <std::size_t Capacity>
concept pointer_capacity = Capacity <= most_pointer_samples;
}  // namespace detail

template <std::size_t Capacity = 16>
  requires detail::pointer_capacity<Capacity>
class pointer {
  static_assert(detail::header_missing<std::integral_constant<std::size_t, Capacity>>,
                "lv::pointer is in <lv/pointer.hpp>: add #include <lv/pointer.hpp>");

 public:
  explicit pointer(display&);
  pointer(display&&) = delete("the pointer keeps a pointer to its display: declare the display first, then the pointer");
};

}  // namespace lv
