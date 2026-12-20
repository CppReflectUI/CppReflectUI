// A picture keeps the address of its room, so a room that ends with the statement is refused.
#include <crui/crui.hpp>
#include <crui/pixels.hpp>

crui::pixels<16, 16> picture{crui::pixel_room<16, 16>{}};
