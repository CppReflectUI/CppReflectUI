// The picture of a slot outlives the call that puts it.
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

constinit crui::pixel_room<8, 8> room;

void put(crui::collage_pictures<1>& pictures) { pictures.put(0, crui::pixels{room}, {0, 0}); }
