#pragma once

// The photo of each drink on a tile and in the summary of the cup, cut out, at 1.5 x target, in the
// order of the enum. The compiler decodes them in each file that includes this header: the drinks
// and the cup.

#include <lv/image.hpp>

namespace coffee {

//! [photos]
constexpr unsigned char espresso_png[] = {
#embed "../../assets/espresso-72.png"
};
constexpr unsigned char lungo_png[] = {
#embed "../../assets/lungo-72.png"
};
constexpr unsigned char cappuccino_png[] = {
#embed "../../assets/cappuccino-72.png"
};
constexpr unsigned char latte_png[] = {
#embed "../../assets/latte-72.png"
};

constexpr decltype(lv::image_file<espresso_png>) photos[] = {
  lv::image_file<espresso_png>,
  lv::image_file<lungo_png>,
  lv::image_file<cappuccino_png>,
  lv::image_file<latte_png>,
};
//! [photos]

}  // namespace coffee
