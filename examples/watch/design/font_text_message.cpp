// The only file that draws the font of text.message: the other files name it with
// crui::font_of<"text.message"> and draw nothing.

#include "../letters.hpp"
#include "design.hpp"

#include <crui/font.hpp>
#include <crui/look.hpp>

namespace {

constexpr unsigned char face_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto type =
  crui::typeface({{"Barlow", 500, face_ttf, crui::ascii_plus<watch::letters_beyond_ascii>}});

}  // namespace

template <>
const crui::drawn_font crui::font_object<"text.message"> = crui::draw<"text.message">(type);
