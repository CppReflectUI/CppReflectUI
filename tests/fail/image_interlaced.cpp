// An interlaced file.
#include <crui/image.hpp>
#include <crui/crui.hpp>

constexpr unsigned char file[] = {
#embed "images/interlaced.png"
};
constexpr auto picture = crui::image_file<file>;

int main() {}
