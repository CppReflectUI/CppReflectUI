#pragma once

// The design tokens of the panel and the sizes. Every file of the panel includes this and
// builds from these. The file has no state and no tree, so including it costs the reading of
// the token file and nothing else.

#include "sizes.hpp"

#include <crui/crui.hpp>

// The splash screen's wordmark is a 624 x 76 picture, larger than the default of 128 x 128.
// Every file of the panel includes this header, so they all agree.
template <>
inline constexpr crui::config crui::cfg<crui::override>{
  .limits = {.compile_time_image = {treadmill::largest_picture}}
};

namespace treadmill {

using namespace crui::units;

constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

}  // namespace treadmill
