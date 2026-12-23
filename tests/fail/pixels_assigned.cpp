// A picture is not written over with another: the widgets that follow it keep its address.
#include <crui/crui.hpp>
#include <crui/pixels.hpp>

constinit crui::pixel_room<16, 16> room;
crui::pixels first{room};
crui::pixels second{room};
void swap_them() { first = second; }
