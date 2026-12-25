#pragma once

// Everything of CppReflectUI that is not a platform or a tool: the core (crui/crui.hpp) and every opt-in
// header. A file that includes it pays the compile time of all of them; docs/which-header.md says
// which header each name needs. Signal (crui/signal.hpp, crui/signal_type.hpp, crui/signal_fonts.hpp,
// crui/signal_lamps.hpp, crui/signal_motion.hpp, crui/signal_gesture.hpp), the file of the icon font
// (crui/icons_font.hpp, 490 KB that only the file drawing the font needs), the host
// (crui/host.hpp), threads (crui/ui_scheduler.hpp), the agent kit (crui/mcp.hpp) and PNG output
// (crui/png.hpp) are included one by one.

#include <crui/color_rule.hpp>
#include <crui/encoded_image.hpp>
#include <crui/font.hpp>
#include <crui/encoder.hpp>
#include <crui/gesture.hpp>
#include <crui/icons.hpp>
#include <crui/image.hpp>
#include <crui/list.hpp>
#include <crui/look.hpp>
#include <crui/mode_look.hpp>
#include <crui/crui.hpp>
#include <crui/keep.hpp>
#include <crui/navigator.hpp>
#include <crui/one_of.hpp>
#include <crui/painted.hpp>
#include <crui/pixels.hpp>
#include <crui/collage.hpp>
#include <crui/shown.hpp>
#include <crui/pointer.hpp>
#include <crui/repeat.hpp>
#include <crui/resolver.hpp>
#include <crui/runtime.hpp>
#include <crui/scaled_font.hpp>
#include <crui/screen_rest.hpp>
#include <crui/theme.hpp>
#include <crui/touch.hpp>
