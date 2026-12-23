// The widgets that follow a picture keep its address, so a copy of it is refused.
#include <crui/crui.hpp>
#include <crui/pixels.hpp>

constinit crui::pixel_room<16, 16> room;
crui::pixels picture{room};
auto copy = picture;
