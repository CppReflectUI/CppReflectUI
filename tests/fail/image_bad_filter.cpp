// A row with filter 7; the format has 0 to 4.
#include <crui/image.hpp>
#include <crui/crui.hpp>

constexpr unsigned char file[] = {
#embed "images/bad_filter.png"
};
constexpr auto picture = crui::image_file<file>;

int main() {}
