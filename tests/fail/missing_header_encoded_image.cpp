// crui/crui.hpp alone: the error names the header of the name (crui/detail/missing.hpp).
#include <crui/crui.hpp>

constexpr unsigned char png[] = {1, 2, 3};
constexpr auto picture = crui::encoded_image<png>;
