#pragma once

// The design tokens of the panel and the sizes. Every page of the panel includes this and
// builds its tree from these. The file has no state and no tree, so including it costs the
// reading of the token file and nothing else.

#include "icons.hpp"
#include "sizes.hpp"

#include <crui/crui.hpp>

namespace printer {

using namespace crui::units;

//! [tokens]
constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;
//! [tokens]

}  // namespace printer
