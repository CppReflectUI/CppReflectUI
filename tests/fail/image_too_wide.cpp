// 70000 pixels wide, in a project that raised the pixel limit.
#include <crui/image.hpp>
#include <crui/crui.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.limits = {.compile_time_image = {100000}}};

constexpr unsigned char file[] = {
#embed "images/wide_70000.png"
};
constexpr auto picture = crui::image_file<file>;

int main() {}
