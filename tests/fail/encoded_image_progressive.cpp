// LVGL's JPEG decoder reads baseline files only.
#include <crui/encoded_image.hpp>
#include <crui/crui.hpp>

constexpr unsigned char file[] = {
#embed "images/progressive.jpg"
};
constexpr auto picture = crui::encoded_image<file>;

int main() {}
