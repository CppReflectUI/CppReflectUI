// The collage keeps the address of its line.
#include <crui/collage.hpp>

constinit crui::collage_pictures<1> pictures;

void* make() {
  auto node = crui::collage({}, pictures, crui::collage_line<2>{});
  return nullptr;
}
