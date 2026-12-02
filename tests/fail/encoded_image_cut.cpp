// A JPEG file that ends before it says its size.
#include <crui/encoded_image.hpp>
#include <crui/crui.hpp>

constexpr unsigned char file[] = {
#embed "images/cut.jpg"
};
constexpr auto picture = crui::encoded_image<file>;

int main() {}
