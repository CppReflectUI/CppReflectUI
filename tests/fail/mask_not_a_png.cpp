#include <crui/image.hpp>
#include <crui/crui.hpp>

// A mask is decoded by the compiler, from a PNG file.
constexpr unsigned char file[] = {1, 2, 3, 4};
constexpr auto steam = crui::mask_file<file>;
