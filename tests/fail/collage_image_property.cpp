// A picture is drawn at its own size.
#include <crui/crui.hpp>
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

using namespace crui::units;

constinit crui::pixel_room<4, 4> room;
constinit crui::pixels picture{room};
constexpr auto ui = crui::group(crui::collage({}, crui::image({.src = crui::bind(picture), .width = 4 * px})));
void build() { static_cast<void>(crui::mount<ui>(crui::screen_active())); }
