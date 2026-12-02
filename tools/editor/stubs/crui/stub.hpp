#pragma once

// What the generated stub headers fill in: crui/generated.hpp and crui/token_files.hpp
// specialize these templates. Only the stubs have this header.

#include <crui/detail/fixed_string.hpp>

#include <cstddef>
#include <cstdint>

namespace crui::stub {

// A function of a template has a body here, also when nothing is known about what it
// does: its arguments may be types without linkage (a lambda, a tree in an unnamed
// namespace), and Clang warns about such a function when it is used and not defined.
// The body is then `__builtin_unreachable()`, which fits every return type.

/// props_for<"arc">::type is the struct of the properties of an arc. A widget that
/// LVGL does not have has no such type.
template <detail::fixed W>
struct props_for;

/// animatable_for<"arc">::type lists the properties of an arc that crui::animate can run.
template <detail::fixed W>
struct animatable_for;

/// getter<"arc", "value">::call(o) has the type of what lv_arc_get_value returns.
template <detail::fixed W, detail::fixed P>
struct getter;

/// Unit, when Raw is a type: the result of a getter that returns an angle.
template <class Unit, class Raw>
using unit_of = Unit;

/// What `.look` takes: the value of crui::mode_look<"tile">.
struct mode_look_ref {};

/// Stands for a value whose type the stubs do not know. It takes and gives anything,
/// so the editor marks nothing there; GCC checks the value when the program is built.
struct anything {
  constexpr anything() = default;
  template <class... A>
  constexpr anything(A&&...) {}
  template <class T>
  constexpr operator T() const;
};

/// anything, once for each value of a pack: set<"value", "range">(...) takes one argument for each name.
template <auto>
using any_for = anything;

/// The tokens of a file that the stub generator has not seen. Run CMake again, or
/// name the file: cppreflectui_editor_support(TOKENS file.json).
struct unknown_token_file {};

/// The groups of a token file that crui::look can name, as one text of dotted paths with a space
/// between them: tools/editor/generate.py writes one for each token struct. Empty for a struct it
/// has not seen: nothing is checked then.
template <class Tokens>
inline constexpr const char* look_groups = "";

/// token_file<key>::type is the struct of the token file with that key.
template <std::uint64_t Key>
struct token_file {
  using type = unknown_token_file;
};

/// The name of a context of a modifier, as crui::resolved_tokens takes it: {.mode = "day"}.
struct context_name {
  char text[32]{};
  constexpr context_name() = default;
  template <std::size_t N>
  constexpr context_name(const char (&name)[N]) {  // NOLINT: implicit on purpose
    for (std::size_t i = 0; i < N && i < 32; ++i) text[i] = name[i];
  }
};

/// resolver_file<key> is a resolver document of the project: `inputs` holds a context for each of its
/// modifiers, `type` is the struct of its last file. tools/editor/generate.py writes one for each resolver.
template <std::uint64_t Key>
struct resolver_file {
  struct inputs {};
  using type = unknown_token_file;
};

}  // namespace crui::stub
