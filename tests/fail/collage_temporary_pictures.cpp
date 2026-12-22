// The collage keeps the address of its pictures.
#include <crui/collage.hpp>

void* make() {
  auto node = crui::collage({}, crui::collage_pictures<1>{});
  return nullptr;
}
