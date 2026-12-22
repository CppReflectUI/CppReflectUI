// A picture that a collage shows is at most 32767 pixels a side.
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

constinit crui::pixel_room<32768, 1> room;
constinit crui::pixels wide{room};

void put(crui::collage_pictures<1>& pictures) { pictures.put(0, wide, {0, 0}); }
