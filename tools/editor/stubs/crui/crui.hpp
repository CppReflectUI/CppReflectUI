#pragma once

// Editor stub of crui/crui.hpp. These headers declare the public API of CppReflectUI as plain
// C++, so that clangd can complete, document and check code that only GCC 16 builds.
// tools/editor/generate.py copies them next to the generated ones.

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

/// The active screen of the default display.
obj screen_active();

}  // namespace crui
