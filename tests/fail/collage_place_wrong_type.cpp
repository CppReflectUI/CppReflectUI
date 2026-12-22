// .x and .y follow a length.
#include <crui/crui.hpp>
#include <crui/collage.hpp>

constinit crui::collage_pictures<1> pictures;
constinit crui::state pan{crui::counter{0}};
constexpr auto ui = crui::group(crui::collage({.x = crui::bind(pan)}, pictures));
