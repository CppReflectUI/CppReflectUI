// The only file that draws Signal's font of text.title: the characters from the space to the tilde.
#include <crui/signal_type_design.hpp>

namespace {

constexpr unsigned char file[] = {
#embed "fonts/BarlowCondensed-SemiBold.ttf"
};
constexpr auto type = crui::typeface({{"Barlow Condensed", 600, file}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.title", crui::signal::type_design> =
    crui::draw<"text.title", crui::signal::type_design>(type);
