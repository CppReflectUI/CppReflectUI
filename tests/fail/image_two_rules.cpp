// A picture takes one rule for its colours: two of them are one function that calls both.
#include <crui/color_rule.hpp>
#include <crui/crui.hpp>
#include <crui/image.hpp>

constexpr unsigned char row3_png[] = {
#embed "images/row3.png"
};
constexpr auto picture = crui::image_file<row3_png, crui::lightness_inverted, crui::color_kept>;
