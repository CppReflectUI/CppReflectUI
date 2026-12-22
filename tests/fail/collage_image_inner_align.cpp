// Only "tile" is a way a picture of a collage is aligned.
#include <crui/crui.hpp>
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

using namespace crui::units;

constinit crui::pixel_room<4, 4> room;
constinit crui::pixels picture{room};
constexpr auto ui = crui::group(crui::collage({}, crui::image({.inner_align = "center", .src = crui::bind(picture)})));
void build() { static_cast<void>(crui::mount<ui>(crui::screen_active())); }
