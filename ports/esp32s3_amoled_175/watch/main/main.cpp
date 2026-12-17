// The watch on the Waveshare ESP32-S3-Touch-AMOLED-1.75: the pages of examples/watch, and the board as
// its panel and its finger. The board has no bezel: the knob is there for the pages' focus order.

#include "shell.hpp"
#include "state.hpp"

#include <amoled_175.hpp>
#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/pointer.hpp>
#include <crui/signal.hpp>
#include <crui/task.hpp>
#include <phone.hpp>

#include <cstring>
#include <ctime>

static_assert(watch::across == board::across, "the watch is drawn for the panel of this board");

namespace {

using crui::sec;

// Writes the clock and the date of the face from the system clock, once the iPhone has set it. It belongs to the
// whole program: it has no owner.
crui::task<> keep_time() {
  static char shown_time[sizeof "00:00"];
  static char shown_date[sizeof "WED 00 SEP"];
  for (;;) {
    co_await crui::sleep(1 * sec);
    if (!board::phone_told_the_time()) continue;
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    gmtime_r(&now, &local);
    char time_text[sizeof shown_time];
    char date_text[sizeof shown_date];
    std::strftime(time_text, sizeof time_text, "%H:%M", &local);
    std::strftime(date_text, sizeof date_text, "%a %d %b", &local);
    for (char& c : date_text)
      if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    if (std::strcmp(time_text, shown_time) != 0) {
      std::strcpy(shown_time, time_text);
      watch::clock = shown_time;
    }
    if (std::strcmp(date_text, shown_date) != 0) {
      std::strcpy(shown_date, date_text);
      watch::date = shown_date;
    }
  }
}

}  // namespace

// ESP-IDF calls the program here, in a task of its own.
extern "C" void app_main() {
  static crui::application app{{.clock = &board::since_start}};
  static board::amoled_175 panel{app};
  if (!panel) return;
  crui::display* display = board::display_on(app, panel, crui::signal::dark);
  if (display == nullptr) return;
  static crui::encoder knob{*display};  // before the widgets: they join its focus order
  static crui::pointer finger{*display, panel};
  if (!watch::start(display->screen())) return;
  board::start_phone();
  crui::spawn(keep_time());
  app.run();
}
