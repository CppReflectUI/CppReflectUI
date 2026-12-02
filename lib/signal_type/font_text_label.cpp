// The only file that draws Signal's font of text.label: the characters from the space to the tilde.
#include <crui/signal_type_design.hpp>

namespace {

constexpr unsigned char file[] = {
#embed "fonts/BarlowCondensed-Bold.ttf"
};
constexpr auto type = crui::typeface({{"Barlow Condensed", 700, file}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.label", crui::signal::type_design> =
    crui::draw<"text.label", crui::signal::type_design>(type);
