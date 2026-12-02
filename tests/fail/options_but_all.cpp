#include <crui/crui.hpp>
enum class quality { best, medium };
constexpr auto o = crui::options_of<quality, crui::but<quality::best, quality::medium>>;
