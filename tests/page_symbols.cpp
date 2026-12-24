// A page whose tree must not be stored: the object file of this file defines no symbol `kept_out`
// (tools/check_symbols.py --absent, the test page_symbols).
//
// A tree is a constant that the compiler reads; the program needs none of its bytes. A node is mostly
// slots that hold nothing, so a stored tree is large: a page of the watch was 0.5 to 6.8 MB of zeros
// in the image of an ESP32-S3, because crui::page kept the address of its tree.

#include <crui/crui.hpp>
#include <crui/shown.hpp>

static constexpr auto kept_out = crui::group(crui::label({.text = "a page"}), crui::button({.ext_click_area = 24}));

extern const crui::page a_page;
constinit const crui::page a_page = crui::page_of<kept_out>;
