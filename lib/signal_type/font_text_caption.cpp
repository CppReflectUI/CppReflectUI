// The only file that draws Signal's font of text.caption: the characters from the space to the tilde.
#include <crui/signal_type_design.hpp>

namespace {

constexpr unsigned char file[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto type = crui::typeface({{"Barlow", 500, file}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.caption", crui::signal::type_design> =
    crui::draw<"text.caption", crui::signal::type_design>(type);
