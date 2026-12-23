// A text over a picture.
#include <crui/crui.hpp>
#include <crui/png.hpp>

using namespace crui::units;

constexpr auto ui = crui::group(crui::image({.src = "A:photo.png"}), crui::label({.align = "center", .text = "Berlin"}));

void build(crui::obj screen) { crui::place<ui>(screen); }
