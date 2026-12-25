#pragma once

// The composite design token types of the W3C Design Tokens format, as plain structs.

#include <crui/units.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <string>
#include <string_view>

namespace crui {

namespace detail {
// The characters of the icons that a typography token lists by name. crui/icons.hpp defines both, so that only a file
// that shows icons reads the names. Whether it did is asked where a token is read, not by a concept: a concept keeps its
// first answer, and a header may ask before crui/icons.hpp is included.
template <class D>
struct icon_book;
template <class D>
consteval std::string text_of_icons(std::string_view names);
template <class D>
consteval bool knows_icons() {
  return std::meta::is_complete_type(std::meta::substitute(^^icon_book, {^^D}));
}
}  // namespace detail

// "color" written #rrggbbaa: a color with its alpha, 0 to 255. A look turns the alpha into the
// opacity property that goes with the color (bg_color: bg_opa). Any other use of the token is
// refused, because a style color has no alpha.
struct rgba_color {
  lv_color_t color{};
  std::uint8_t alpha = 255;
};

// "cubicBezier": the two control points of an easing curve.
struct bezier {
  double x1 = 0, y1 = 0, x2 = 1, y2 = 1;
  friend constexpr bool operator==(const bezier&, const bezier&) = default;
};

// "shadow". When the token is a list of shadows, this is the first one.
struct shadow_token {
  lv_color_t color{};
  length offset_x, offset_y, blur, spread;
};

// "border".
struct border_token {
  lv_color_t color{};
  length width;
  std::string_view style;  // solid, dashed, ...
};

// "typography".
struct typography_token {
  std::string_view font_family;
  length font_size;
  std::int32_t font_weight = 400;
  length letter_spacing;
  double line_height = 1;  // a multiple of the font size

  // Which characters the font holds, from the token's "$extensions" (docs/fonts.md), as they are written there. All
  // empty: the space to the tilde.
  std::string_view characters{};        // these and no others
  std::string_view extra_characters{};  // the space to the tilde and these
  std::string_view icons{};             // the icons of these names (crui/icons.hpp)
};

// "transition".
struct transition_token {
  crui::duration duration, delay;
  bezier timing;
};

struct gradient_stop {
  lv_color_t color{};
  double position = 0;  // 0 to 1
};

// "gradient": up to eight stops.
struct gradient_token {
  std::array<gradient_stop, 8> stops{};
  std::size_t count = 0;
};

}  // namespace crui
