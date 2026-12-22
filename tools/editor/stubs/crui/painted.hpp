#pragma once

// Editor stub of crui/painted.hpp: a part of the screen whose pixels the program computes as LVGL draws it.
//
//   void draw(crui::painted_line& line, crui::angle heading) { crui::copy_turned(line, tile, {.turn = heading}); }
//
//   crui::group(crui::painted(&draw, heading))

#include <crui/computed.hpp>
#include <crui/detail/missing.hpp>
#include <crui/display.hpp>
#include <crui/pixels.hpp>
#include <crui/tree.hpp>
#include <crui/units.hpp>
#include <lvgl/lvgl.h>

#include <type_traits>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/painted.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// One line of the pixels being painted: the columns left() to right() - 1 of line y() of the widget.
class painted_line {
 public:
  painted_line(const painted_line&) = delete;
  int y() const;
  int left() const;
  int right() const;
  int width() const;
  int height() const;
  /// Sets the pixel of column x.
  void put(int x, lv_color_t colour);
  /// Sets every pixel of the line.
  void fill(lv_color_t colour);
};

/// Where a picture lies on a painted widget: its pixel `pivot` at the widget's place `at`, sized by
/// `scale` and turned clockwise by `turn` about that place, in tenths of a degree. With `repeat` the picture
/// goes on in every direction.
struct placement {
  point at{};
  point pivot{};
  crui::scale scale{};
  crui::decidegrees turn{};
  bool repeat = false;
};

/// Copies into the line what the picture shows there, placed, sized and turned.
template <int Width, int Height>
void copy_turned(painted_line& line, const pixels<Width, Height>& picture, const placement& where) {}

namespace detail {
template <class... Deps>
using line_painter = void (*)(painted_line&, value_of<Deps>...);
template <class... Deps>
struct painted_node {};
template <class... Deps>
inline constexpr bool is_structural<painted_node<Deps...>> = true;
}  // namespace detail

/// Paints the widget that holds it: paint(line, values...) for each line of pixels, with the values of the
/// states, and again after one of them changes.
template <class F, dependency... Deps>
  requires std::is_convertible_v<F, detail::line_painter<Deps...>>
constexpr detail::painted_node<Deps...> painted(F paint, const Deps&... states) {
  return {};
}
template <class F, class... T>
  requires(!(dependency<T> && ...))
void painted(F, const T&...) = delete(
    "crui::painted follows states: each argument after the function is a crui::state or a crui::computed");

}  // namespace crui
