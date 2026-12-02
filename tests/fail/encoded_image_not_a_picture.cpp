// A licence text is neither a PNG nor a JPEG.
#include <crui/encoded_image.hpp>
#include <crui/crui.hpp>

constexpr unsigned char file[] = {
#embed "fonts/OFL.txt"
};
constexpr auto picture = crui::encoded_image<file>;

int main() {}
