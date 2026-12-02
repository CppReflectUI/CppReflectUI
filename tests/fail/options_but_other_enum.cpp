#include <crui/crui.hpp>
enum class quality { best, medium };
enum class other { x };
constexpr auto o = crui::options_of<quality, crui::but<other::x>>;
