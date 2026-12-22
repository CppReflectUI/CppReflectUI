// A slot keeps the address of its picture, and the collage that of its pictures.
#include <crui/collage.hpp>

void copy(const crui::collage_pictures<1>& pictures) { crui::collage_pictures<1> other{pictures}; }
