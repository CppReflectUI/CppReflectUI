#pragma once

// The core of CppReflectUI: what nearly every program writes. A feature that costs a file compile time
// whether or not it uses it has a header of its own (docs/which-header.md); crui/all.hpp includes them all.

#include <crui/animate.hpp>
#include <crui/application.hpp>
#include <crui/computed.hpp>
#include <crui/display.hpp>
#include <crui/match.hpp>
#include <crui/options.hpp>
#include <crui/owned.hpp>
#include <crui/state.hpp>
#include <crui/style.hpp>
#include <crui/task.hpp>
#include <crui/tokens.hpp>
#include <crui/tree.hpp>
#include <crui/view.hpp>
#include <crui/detail/missing.hpp>

namespace crui {

// The active screen of the default display.
inline obj screen_active() { return obj{lv_screen_active()}; }

}  // namespace crui
