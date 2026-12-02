// Sixteen bits for each channel.
#include <crui/image.hpp>
#include <crui/crui.hpp>

constexpr unsigned char file[] = {
#embed "images/deep.png"
};
constexpr auto picture = crui::image_file<file>;

int main() {}
