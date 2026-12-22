// A picture of a collage is in no row.
#include <crui/crui.hpp>
#include <crui/list.hpp>
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

using namespace crui::units;

struct place {
  crui::length at;
  bool gone;
};

constinit crui::pixel_room<4, 4> room;
constinit crui::pixels picture{room};
constexpr auto ui = crui::group(crui::collage({}, crui::image({.hidden = crui::bind(&place::gone), .src = crui::bind(picture)})));
void build() { static_cast<void>(crui::mount<ui>(crui::screen_active())); }
