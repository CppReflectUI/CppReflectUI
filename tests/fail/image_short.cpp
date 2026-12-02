// The file says four rows and holds three.
#include <crui/image.hpp>
#include <crui/crui.hpp>

constexpr unsigned char file[] = {
#embed "images/short.png"
};
constexpr auto picture = crui::image_file<file>;

int main() {}
