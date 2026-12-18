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
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>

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

// The kinds of notification, in the order of Apple's categories.
constexpr const char* kinds[] = {"OTHER",    "CALL",   "MISSED CALL", "VOICEMAIL", "SOCIAL",   "CALENDAR",
                                 "EMAIL",    "NEWS",   "HEALTH",      "BUSINESS",  "LOCATION", "MEDIA"};

// `from` as the watch's fonts can draw it, into `to`: ASCII and the Polish letters. Typographic quotes, dashes and
// the ellipsis become their ASCII forms, a line break a space, and anything else is left out, as is a character
// that the phone cut in two.
void drawable(std::string_view from, char* to) {
  static constexpr std::string_view polish = "ąćęłńóśźżĄĆĘŁŃÓŚŹŻ";
  static constexpr std::pair<std::string_view, std::string_view> plain[] = {
    {"\u2018", "'"}, {"\u2019", "'"}, {"\u201a", "'"}, {"\u201c", "\""}, {"\u201d", "\""}, {"\u201e", "\""},
    {"\u2013", "-"}, {"\u2014", "-"}, {"\u2026", "..."}, {"\u00a0", " "}, {"\n", " "},
  };
  std::size_t out = 0;
  for (std::size_t at = 0; at < from.size();) {
    const auto lead          = static_cast<unsigned char>(from[at]);
    const std::size_t length = lead < 0x80 ? 1 : lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;
    const std::string_view one = from.substr(at, length);
    at += length;
    if (one.size() != length) break;
    std::string_view keep;
    if (lead >= 0x20 && lead < 0x7f) keep = one;
    if (length == 2 && polish.find(one) != std::string_view::npos) keep = one;
    for (const auto& [wide, narrow] : plain)
      if (one == wide) keep = narrow;
    if (out + keep.size() > board::phone_title_bytes + board::phone_text_bytes) break;
    std::memcpy(to + out, keep.data(), keep.size());
    out += keep.size();
  }
  to[out] = 0;
}

// `text` in capitals, which is how the chip of a message is set: ASCII, and the Polish letters.
void in_capitals(char* text) {
  static constexpr std::pair<std::string_view, std::string_view> polish[] = {
    {"ą", "Ą"}, {"ć", "Ć"}, {"ę", "Ę"}, {"ł", "Ł"}, {"ń", "Ń"}, {"ó", "Ó"}, {"ś", "Ś"}, {"ź", "Ź"}, {"ż", "Ż"},
  };
  for (char* c = text; *c != 0; ++c) {
    if (*c >= 'a' && *c <= 'z') *c = static_cast<char>(*c - 'a' + 'A');
    for (const auto& [small, capital] : polish)
      if (std::string_view{c, 2} == small) std::memcpy(c, capital.data(), 2);
    if (static_cast<unsigned char>(*c) >= 0x80) ++c;  // the second byte of a letter
  }
}

void write_the_message() {
  constexpr std::size_t room = board::phone_title_bytes + board::phone_text_bytes + 1;
  static char app[board::phone_app_bytes + 1];
  static char title[room];
  static char text[room];
  static std::uint32_t seen = 0;
  const board::phone_message m = board::phone_newest_message();
  if (m.sequence == seen) return;
  seen = m.sequence;
  if (!m.there) return watch::put_message_away();
  drawable(m.app, app);
  in_capitals(app);
  drawable(m.title, title);
  drawable(m.text, text);
  watch::message_kind  = *app != 0 ? app : kinds[m.category < std::size(kinds) ? m.category : 0];
  watch::message_title = title;
  watch::message_text  = text;
  watch::show_message();
}

void tell_of_dismissals() {
  static int told = 0;
  if (watch::dismissed.get().value == told) return;
  told = watch::dismissed.get().value;
  board::phone_dismiss_message();
}

// Writes what the phone's link says into the states of the watch. It belongs to the whole program: it has no
// owner.
crui::task<> follow_the_phone() {
  for (;;) {
    co_await crui::sleep(look_again);
    write_the_pairing_code();
    write_the_message();
    tell_of_dismissals();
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
