// A collage keeps the address of its line.
#include <crui/collage.hpp>

void copy(const crui::collage_line<2>& line) { crui::collage_line<2> other{line}; }
