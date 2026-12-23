#pragma once

// Editor stub of crui/detail/theme_styles.hpp.

#include <crui/config.hpp>

namespace crui {

namespace stub {
struct theme_access;
}  // namespace stub

/// What crui::theme returns: the styles of a theme in read-only memory. Give it to an
/// crui::display as its last argument.
class theme_styles {
 public:
  constexpr theme_styles() = default;
  /// True for a theme that sets nothing.
  constexpr bool empty() const { return !set_; }

 private:
  friend struct stub::theme_access;
  constexpr explicit theme_styles(bool set) : set_(set) {}
  bool set_ = false;
};

namespace stub {

struct theme_access {
  // A theme that sets something: the stubs do not look at what.
  static constexpr theme_styles some() { return theme_styles{true}; }
};

/// The themes that crui::themes_of lists.
template <const theme_styles&... T>
struct theme_list {};

}  // namespace stub

/// The themes that a program gives its display. The text of every tree is checked with each of them:
///   template <> inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;
template <const theme_styles&... T>
inline constexpr stub::theme_list<T...> themes_of{};

/// The declaration of the program's themes, in the header that every file with a tree includes. A display starts with
/// the first.
template <class = override>
inline constexpr stub::theme_list<> display_themes{};

}  // namespace crui
