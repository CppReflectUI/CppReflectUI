// The watch on the Waveshare ESP32-S3-Touch-AMOLED-1.75: the pages of examples/watch, and the board as
// its panel and its finger. The board has no bezel of its own: a finger that slides along the rim of the
// face turns the knob.

#include "follow_map.hpp"
#include "follow_weather.hpp"
#include "messages.hpp"
#include "screens/pages.hpp"
#include "shell.hpp"
#include "state.hpp"

#include <amoled_175.hpp>
#include <card.hpp>
#include <clock.hpp>
#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/touch.hpp>
#include <crui/signal.hpp>
#include <crui/task.hpp>
#include <net.hpp>
#include <phone.hpp>
#include <place.hpp>
#include <sound.hpp>

#include <chrono>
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

void write_the_time(std::chrono::seconds since_1970) {
  static char shown_time[sizeof "00:00"];
  static char shown_date[sizeof "WED 00 SEP"];
  const std::time_t now = since_1970.count();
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

// A notification of the phone as a message of the watch: its texts as the fonts draw them, and its app, or its
// kind where the phone did not name the app, in capitals.
watch::message as_message(const board::phone_message& m) {
  constexpr std::size_t room = board::phone_title_bytes + board::phone_text_bytes + 1;
  static_assert(sizeof(watch::message::title) >= room && sizeof(watch::message::kind) > board::phone_app_bytes);
  watch::message out{.id = {m.id}, .kind = {}, .title = {}, .text = {}};
  drawable(m.app, out.kind);
  in_capitals(out.kind);
  if (*out.kind == 0) std::strcpy(out.kind, kinds[m.category < std::size(kinds) ? m.category : 0]);
  drawable(m.title, out.title);
  drawable(m.text, out.text);
  return out;
}

void write_the_messages() {
  using kind = board::phone_event::kind;
  while (const auto event = board::phone_next_event()) {
    const watch::message_id id{event->message.id};
    if (event->what == kind::gone) watch::clear_message(id);
    else watch::receive(as_message(event->message), event->what == kind::arrived);
  }
}

void tell_of_dismissals() {
  while (const auto id = watch::take_a_dismissal()) board::phone_dismiss_message(id->value);
}

// Writes what the phone's link says into the states of the watch. It belongs to the whole program: it has no
// owner.
// The ring: three rising notes and a rest, played again while the alarm rings or the timer is up.
// The chime: two short notes.
using namespace std::chrono_literals;
constexpr board::note ring[]{{880, 150ms}, {1175, 150ms}, {1568, 300ms}, {0, 400ms}};
constexpr board::note chime[]{{1568, 90ms}, {2093, 140ms}};
constexpr int looks_a_ring = 4;  // the ring lasts one second, and the phone is looked at four times in it
constinit int looks_to_ring = 0;

board::loudness how_loud() { return {static_cast<std::uint8_t>(watch::volume.get().value)}; }

// Called at each look at the phone.
void sound_what_is_asked() {
  if (!watch::rings_now()) {
    if (looks_to_ring != 0) board::hush();
    looks_to_ring = 0;
  } else if (looks_to_ring-- <= 0) {
    board::play(ring, how_loud());
    looks_to_ring = looks_a_ring - 1;
  }
  if (watch::take_a_chime()) board::play(chime, how_loud());
}

// The page says who the weather is from: Open-Meteo asks for that.
void show_the_weather() {
  if (const auto told = take_the_weather())
    watch::set_weather({.sky_code = told->sky_code,
                        .now      = told->now,
                        .highest  = told->highest,
                        .lowest   = told->lowest,
                        .from     = "OPEN-METEO.COM"});
}

// The map is looked at more often than the rest: a tile that has come shows within a frame or two.
constexpr auto map_looks_again = 30 * ms;
crui::task<> follow_the_map_page() {
  for (;;) {
    co_await crui::sleep(map_looks_again);
    show_the_map(watch::nav.current() == watch::screen::map);
  }
}

crui::task<> follow_the_phone() {
  for (;;) {
    co_await crui::sleep(look_again);
    write_the_pairing_code();
    write_the_messages();
    tell_of_dismissals();
    if (watch::take_a_forgetting()) board::phone_forget();
    sound_what_is_asked();
    show_the_weather();
    if (const auto now = board::local_time()) write_the_time(*now);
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
  static crui::encoder knob{*display, panel};  // before the widgets: they join its focus order
  static crui::touch finger{*display, panel};  // two fingers: the panel reads the chip's whole report
  if (!watch::start(display->screen())) return;
  board::start_phone();
  board::start_sound();
  board::start_net();
  board::start_clock();
  board::start_place();
  board::start_card();
  follow_the_weather();
  follow_the_map();
  crui::spawn(follow_the_phone());
  crui::spawn(follow_the_map_page());  // belongs to the whole program
  app.run();
}
