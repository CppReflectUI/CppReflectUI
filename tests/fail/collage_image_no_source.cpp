// A picture needs its pixels.
#include <crui/crui.hpp>
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

using namespace crui::units;

constexpr auto ui = crui::group(crui::collage({}, crui::image({.x = 4 * px})));
void build() { static_cast<void>(crui::mount<ui>(crui::screen_active())); }
