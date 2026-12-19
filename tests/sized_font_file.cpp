// The only file that draws the sizes of `shared_digits`: tests/sized_font.cpp names them and draws nothing.

#include <crui/font.hpp>

namespace {

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};

}  // namespace

//! [shared]
extern const crui::sized_font shared_digits;  // the header's line: without it, a const stays in its file

constinit const crui::sized_font shared_digits = crui::font<barlow_ttf>.sizes(20 * px, 24 * px, "0123456789", 4 * px);
//! [shared]
