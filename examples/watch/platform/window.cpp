// watch_window: the watch in a window, the only file that knows the platform. The mouse is the
// finger and the mouse wheel is the bezel. The keys stand for the motion sensor: L looks at the watch,
// A lowers the arm, S lays the watch down still. It needs SDL2
// (cmake -DCPPREFLECTUI_BUILD_WINDOW_EXAMPLES=ON).
// editor-check: skip, it needs SDL2, which the window examples find in CMake

#include "../calendar.hpp"
#include "../messages.hpp"
#include "../screens/pages.hpp"
#include "../shell.hpp"
#include "../state.hpp"
#include "../wifi.hpp"

#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/host.hpp>
#include <crui/pointer.hpp>
#include <crui/screen_rest.hpp>
#include <crui/signal.hpp>
#include <sdl_window.hpp>

namespace {

constinit crui::frame<watch::across, watch::across> frame;

void the_sensor_says(char key) {
  if (key == 'l') watch::rest.set_attention(crui::attention::looked_at);
  if (key == 'a') watch::rest.set_attention(crui::attention::away);
  if (key == 's') watch::rest.set_attention(crui::attention::still);
}

}  // namespace

int main() {
  crui::application app{crui::host};
  platform::sdl_window window{app, "watch", frame};
  if (!window) return 1;
  crui::display display{app, frame, window, crui::signal::dark};
  crui::pointer mouse{display, window};
  crui::encoder wheel{display, window};  // before the widgets: they join its focus order
  if (!watch::start(display.screen())) return 2;
  window.on_key(&the_sensor_says);
  crui::effect light{[&window](crui::percent now) { window.shine(now); }, watch::panel_light};
  light.start();
  watch::receive_samples();
  watch::set_sample_weather();
  watch::set_sample_wifi();
  watch::set_sample_day();
  watch::set_sample_calendar();
  return app.run();  // until the window is closed
}
