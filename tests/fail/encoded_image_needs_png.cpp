// Compiled as if LVGL had no PNG decoder (see tests/CMakeLists.txt).
#include <crui/encoded_image.hpp>
#include <crui/crui.hpp>

constexpr unsigned char file[] = {
#embed "images/ring.png"
};
constexpr auto picture = crui::encoded_image<file>;

int main() {}
