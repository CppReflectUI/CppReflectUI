#pragma once

// Editor stub of crui/look.hpp: a group of the project's design tokens as a style, by name.
//
//   template <>
//   inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};
//
//   crui::button({.style = crui::look<"queue.card">})
//   crui::button({.style = crui::look<"tile tile.print"> | crui::look_of<"tile", Page>})
//
// The editor marks a look that names no group of the token file, where it is written: the stub
// of the token file lists the groups (crui/token_files.hpp, `look_groups`). It does not check the
// entries of a group against the style properties, nor the path of crui::look_of, which GCC does.

#include <crui/detail/missing.hpp>
#include <crui/config.hpp>
#include <crui/detail/fixed_string.hpp>
#include <crui/font.hpp>
#include <crui/repeat.hpp>
#include <crui/stub.hpp>
#include <crui/style.hpp>

#include <string_view>
#include <type_traits>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/look.hpp"> = true;
}  // namespace crui::detail

namespace crui {

namespace stub {

struct no_design {};

// Whether every look of the space separated `looks` is one of the space separated `groups`.
constexpr bool names_groups(std::string_view looks, std::string_view groups) {
  while (!looks.empty()) {
    const auto start = looks.find_first_not_of(" \t\n");
    if (start == std::string_view::npos) break;
    looks.remove_prefix(start);
    const auto word = looks.substr(0, looks.find_first_of(" \t\n"));
    looks.remove_prefix(word.size());
    bool found = false;
    for (auto rest = groups; !rest.empty() && !found;) {
      const auto group = rest.substr(0, rest.find(' '));
      found = group == word;
      rest.remove_prefix(group.size() + (group.size() < rest.size() ? 1 : 0));
    }
    if (!found) return false;
  }
  return true;
}

}  // namespace stub

/// The tokens of a project and the typeface that draws its fonts. Specialize crui::design<crui::override>
/// with this once, before the first look.
template <class Tokens>
struct design_of {
  Tokens tokens;
  typeface type{};
};

/// The design of a project: the primary template holds none. Specialize it once, as crui::cfg.
template <class = override>
inline constexpr stub::no_design design{};

/// The font object that a file of its own defines: template <> const crui::drawn_font
/// crui::font_object<"text.title"> = crui::draw<"text.title">(type);
using drawn_font = lv_font_t;

template <detail::fixed Name, class D = override>
extern const drawn_font font_object;

namespace stub {

template <detail::fixed Paths, class D>
consteval style_t checked_look() {
  static_assert(requires { design<D>.tokens; },
                "crui: no design is registered for crui::look. Name the token file once, before the first look: "
                "template <> inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};");
  if constexpr (requires { design<D>.tokens; }) {
    static_assert(names_groups(Paths.sv(), look_groups<std::remove_cvref_t<decltype(design<D>.tokens)>>) ||
                      std::string_view{look_groups<std::remove_cvref_t<decltype(design<D>.tokens)>>}.empty(),
                  "crui: this look names no group of the token file. Write the path of a group as the token file has "
                  "it: crui::look<\"queue.card\">; several looks are separated by spaces. The groups are listed in "
                  "crui/token_files.hpp, under look_groups.");
  }
  return {};
}

}  // namespace stub

/// The look of one or several groups of the project's tokens, as a style: crui::look<"queue.card">,
/// or crui::look<"tile tile.print"> where a later one wins. D picks the registered design.
template <detail::fixed Paths, class D>
  requires detail::included<"crui/look.hpp">
inline constexpr stub::style_t look<Paths, D> = stub::checked_look<Paths, D>();

/// The look named for an enumerator: crui::look_of<"tile", subpage::print> is crui::look<"tile.print">.
template <detail::fixed Prefix, auto V, class D = override>
  requires std::is_enum_v<decltype(V)>
inline constexpr stub::style_t look_of{};

/// A font that another file draws: crui::label({.style = {.text_font = crui::font_of<"text.title">}}).
/// Name the path of a typography token. GCC checks the name against the token file.
template <detail::fixed Name, class D = override>
inline constexpr token<const lv_font_t*> font_of{};

/// The font that the typography token `Name` asks for, from the files of `type`: the initializer
/// of crui::font_object<Name> in the file that defines it.
template <detail::fixed Name, class D = override>
consteval drawn_font draw(const typeface&) {
  return {};
}

}  // namespace crui
