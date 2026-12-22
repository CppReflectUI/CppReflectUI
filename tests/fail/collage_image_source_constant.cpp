// .src follows a picture; it is no constant.
#include <crui/crui.hpp>
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

using namespace crui::units;

constinit lv_image_dsc_t description{};
constexpr auto ui = crui::group(crui::collage({}, crui::image({.src = &description})));
void build() { static_cast<void>(crui::mount<ui>(crui::screen_active())); }
