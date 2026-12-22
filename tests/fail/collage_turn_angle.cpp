// .turn follows tenths of a degree, not whole degrees.
#include <crui/crui.hpp>
#include <crui/collage.hpp>

using namespace crui::units;

constinit crui::collage_pictures<1> pictures;
constinit crui::state heading{0 * deg};
constexpr auto ui = crui::group(crui::collage({.turn = crui::bind(heading)}, pictures));
