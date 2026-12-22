// .scale follows a size.
#include <crui/crui.hpp>
#include <crui/collage.hpp>

constinit crui::collage_pictures<1> pictures;
constinit crui::state zoom{crui::counter{1}};
constexpr auto ui = crui::group(crui::collage({.scale = crui::bind(zoom)}, pictures));
