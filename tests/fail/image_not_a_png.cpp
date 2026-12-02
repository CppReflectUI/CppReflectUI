// A font file is not a picture.
#include <crui/image.hpp>
#include <crui/crui.hpp>

constexpr unsigned char file[] = {
#embed "fonts/OFL.txt"
};
constexpr auto picture = crui::image_file<file>;

int main() {}
