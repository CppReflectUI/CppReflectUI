// A PNG file that says it is 0 x 0 pixels.
#include <crui/encoded_image.hpp>
#include <crui/crui.hpp>

constexpr unsigned char file[] = {
#embed "images/empty.png"
};
constexpr auto picture = crui::encoded_image<file>;

int main() {}
