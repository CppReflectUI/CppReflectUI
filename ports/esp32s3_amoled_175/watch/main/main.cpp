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

#include <cstdio>
#include <cstring>
#include <ctime>
#include <optional>

static_assert(watch::across == board::across, "the watch is drawn for the panel of this board");

namespace {

using crui::ms;

// How often the face asks the phone's link what is new: soon enough for a code to show as the phone asks for it.
constexpr auto look_again = 250 * ms;

void write_the_time() {
  static char shown_time[sizeof "00:00"];
  static char shown_date[sizeof "WED 00 SEP"];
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

void write_the_pairing_code() {
  static char shown[sizeof "000000"];
  static std::optional<std::uint32_t> last;
  const std::optional<std::uint32_t> code = board::phone_pairing_code();
  if (code == last) return;
  last = code;
  if (!code) {
    watch::pairing_code = "";
    return;
  }
  std::snprintf(shown, sizeof shown, "%06u", static_cast<unsigned>(*code));
  watch::pairing_code = shown;
}

// Writes what the phone's link says into the states of the watch. It belongs to the whole program: it has no
// owner.
crui::task<> follow_the_phone() {
  for (;;) {
    co_await crui::sleep(look_again);
    write_the_pairing_code();
    if (board::phone_told_the_time()) write_the_time();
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
  crui::spawn(follow_the_phone());
  app.run();
}
