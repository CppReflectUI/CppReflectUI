// A picture that a collage shows is at most 32767 pixels a side.
#include <crui/crui.hpp>
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

using namespace crui::units;

constinit crui::pixel_room<32768, 1> room;
constinit crui::pixels picture{room};
constexpr auto ui = crui::group(crui::collage({}, crui::image({.src = crui::bind(picture)})));
void build() { static_cast<void>(crui::mount<ui>(crui::screen_active())); }
