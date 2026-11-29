#pragma once

// The photo of each drink on a tile and in the summary of the cup, cut out, at 1.5 x target, in the
// order of the enum. Each is decoded once, in a file of its own (images/image_<name>.cpp), and the
// drinks and the cup name it.

#include <lv/image.hpp>

namespace coffee {

//! [photos]
constexpr decltype(lv::image_of<"espresso-72">) photos[] = {
  lv::image_of<"espresso-72">,
  lv::image_of<"lungo-72">,
  lv::image_of<"cappuccino-72">,
  lv::image_of<"latte-72">,
};
//! [photos]

}  // namespace coffee
