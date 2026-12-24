#pragma once

// Editor stub of crui/collage.hpp: pictures laid in one collage, placed, sized and turned together.
//
//   constinit crui::collage_pictures<2> pictures;
//   constinit crui::state zoom{crui::scale{256}};
//
//   pictures.put(0, tile, {-128, -128});
//   crui::group(crui::collage({.scale = crui::bind(zoom)}, pictures))
//   crui::group(crui::collage({.scale = crui::bind(zoom)}, crui::image({.src = crui::bind(tile)})))

#include <crui/detail/missing.hpp>
#include <crui/display.hpp>
#include <crui/pixels.hpp>
#include <crui/state.hpp>
#include <crui/tree.hpp>
#include <crui/units.hpp>

#include <concepts>
#include <cstddef>
#include <ranges>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/collage.hpp"> = true;
}  // namespace crui::detail

namespace crui {

/// The pictures of a crui::collage, a fixed number of slots that the program fills. Slot 0 is drawn first.
/// A slot keeps the address of its picture's pixels, so the picture must stay while it is shown.
template <std::size_t N>
  requires detail::collage_slots<N> && detail::included<"crui/collage.hpp">
class collage_pictures<N> {
 public:
  collage_pictures() = default;
  collage_pictures(const collage_pictures&) = delete("a crui::collage keeps the address of its pictures");
  collage_pictures& operator=(const collage_pictures&) = delete("a crui::collage keeps the address of its pictures");

  /// Shows `picture` in `slot`, its top left corner at `at` of the collage.
  template <int Width, int Height>
  void put(std::size_t, const pixels<Width, Height>&, point) {}
  template <int Width, int Height>
  void put(std::size_t, const pixels<Width, Height>&&, point) =
    delete("the collage keeps the address of the picture: it must outlive the call");
  /// The same, the picture going on in every direction.
  template <int Width, int Height>
  void put_repeated(std::size_t, const pixels<Width, Height>&, point) {}
  template <int Width, int Height>
  void put_repeated(std::size_t, const pixels<Width, Height>&&, point) =
    delete("the collage keeps the address of the picture: it must outlive the call");
  void hide(std::size_t) {}
  /// Draws the collage again: call it when the pixels of a shown picture have changed.
  void changed() {}
};

/// How a crui::collage_line is drawn: its color and width on the screen, and an edge on both sides.
struct collage_stroke {
  lv_color_t color;
  length width;
  lv_color_t edge_color{};
  length edge_width{};
};

/// A line through at most N points that a crui::collage draws over its pictures.
template <std::size_t N>
  requires detail::line_points<N> && detail::included<"crui/collage.hpp">
class collage_line<N> {
 public:
  collage_line() = default;
  collage_line(const collage_line&) = delete("a crui::collage keeps the address of its line");
  collage_line& operator=(const collage_line&) = delete("a crui::collage keeps the address of its line");

  /// Copies the points and shows the line. True when all of them fit; the ones past N are left out.
  template <std::ranges::input_range Points>
    requires std::convertible_to<std::ranges::range_reference_t<Points>, point>
  bool put(Points&&) {
    return true;
  }
  /// Lays the line's point (0, 0) at `at` of the collage, the line sized by `grown` about it.
  void place(point, crui::scale = {}) {}
  void draw_as(const collage_stroke&) {}
  void hide() {}
};

namespace detail {
template <class T>
struct collage_follows {
  constexpr collage_follows() = default;
  template <class U>
    requires std::same_as<U, T>
  constexpr collage_follows(binding<U>) {}
};
struct no_line {};
template <std::size_t N, class Line = no_line>
struct collage_node {};
template <std::size_t N, class Line>
inline constexpr bool is_structural<collage_node<N, Line>> = true;
template <std::size_t N>
struct collage_images_node {};
template <std::size_t N>
inline constexpr bool is_structural<collage_images_node<N>> = true;
}  // namespace detail

/// Where a collage lies: its point (0, 0) at the widget's middle moved by .x and .y, sized and turned about it.
struct collage_options {
  detail::collage_follows<crui::scale> scale{};
  detail::collage_follows<crui::decidegrees> turn{};
  detail::collage_follows<length> x{};
  detail::collage_follows<length> y{};
};

/// Shows the pictures in one collage in the widget that holds it.
template <std::size_t N>
constexpr detail::collage_node<N> collage(collage_options, const collage_pictures<N>&) {
  return {};
}
template <std::size_t N>
void collage(collage_options, const collage_pictures<N>&&) =
  delete("crui::collage keeps the address of its pictures: declare them at namespace scope");

/// The same with a line over the pictures.
template <std::size_t N, std::size_t Points>
constexpr detail::collage_node<N, collage_line<Points>> collage(collage_options, const collage_pictures<N>&,
                                                                const collage_line<Points>&) {
  return {};
}
template <std::size_t N, std::size_t Points>
void collage(collage_options, const collage_pictures<N>&, const collage_line<Points>&&) =
  delete("crui::collage keeps the address of its line: declare it at namespace scope");

/// The same with the pictures as its children, the first drawn first: each a crui::image with only .src (a
/// crui::bind of a crui::pixels), .x, .y, .hidden and .inner_align = "tile".
template <tree_node... Pictures>
  requires(sizeof...(Pictures) > 0)
constexpr detail::collage_images_node<sizeof...(Pictures)> collage(collage_options, const Pictures&...) {
  return {};
}

}  // namespace crui
