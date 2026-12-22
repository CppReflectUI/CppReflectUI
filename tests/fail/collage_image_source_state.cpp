// A state of a pointer is no crui::pixels.
#include <crui/crui.hpp>
#include <crui/pixels.hpp>
#include <crui/collage.hpp>

using namespace crui::units;

constinit crui::state<const lv_image_dsc_t*> shown{nullptr};
constexpr auto ui = crui::group(crui::collage({}, crui::image({.src = crui::bind(shown)})));
void build() { static_cast<void>(crui::mount<ui>(crui::screen_active())); }
