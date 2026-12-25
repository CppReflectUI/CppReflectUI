// The watch on the Waveshare ESP32-S3-Touch-AMOLED-1.75: the pages of examples/watch, and the board as
// its panel and its finger. The board has no bezel of its own: a finger that slides along the rim of the
// face turns the knob.

#include "drawable.hpp"
#include "follow_calendar.hpp"
#include "follow_map.hpp"
#include "follow_music.hpp"
#include "follow_route.hpp"
#include "follow_weather.hpp"
#include "follow_wifi.hpp"
#include "messages.hpp"
#include "screens/pages.hpp"
#include "shell.hpp"
#include "state.hpp"
#include "wifi.hpp"

#include <amoled_175.hpp>
#include <card.hpp>
#include <clock.hpp>
#include <flash.hpp>
#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/keep.hpp>
#include <crui/scenario.hpp>
#include <crui/touch.hpp>
#include <crui/signal.hpp>
#include <crui/task.hpp>
#include <esp_system.h>
#include <net.hpp>
#include <phone.hpp>
#include <place.hpp>
#include <power.hpp>
#include <sound.hpp>
#include <steps.hpp>
#include <wrist.hpp>

#include <chrono>
#include <array>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>

static_assert(watch::across == board::across, "the watch is drawn for the panel of this board");

void say(std::string_view line);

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

board::loudness how_loud() { return {static_cast<std::uint8_t>(watch::kept.volume.get().value)}; }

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
    pass_the_route_on();
    follow_the_wifi();
    const auto now = board::local_time();
    show_the_calendar(now);
    if (now) {
      write_the_time(*now);
      watch::set_day(std::chrono::floor<std::chrono::days>(std::chrono::sys_seconds{*now}));
    }
  }
}

// What the quick settings switch on the board: each runs at the start and at every change.
void follow_the_switches(board::amoled_175& panel) {
  static board::amoled_175* const lit = &panel;
  static crui::effect light{[](crui::percent to) { lit->shine(to); }, watch::panel_light};
  static crui::effect phone{[](bool on) { board::let_the_phone_in(on); }, watch::kept.phone};
  light.start();
  phone.start();
}

// The wearer asked for a restart: what is set is written first, since the power goes before the keeper's rest
// is over.
void follow_the_restart(crui::keeper<watch::settings>& keeps) {
  static crui::keeper<watch::settings>* const store = &keeps;
  static crui::effect restart{
    [](crui::counter asked) {
      if (asked.value == 0) return;
      static_cast<void>(store->save());
      say("restart: the power is taken off and given back");
      if (board::restart_the_power()) return;
      say("restart: the power chip did not take it, the processor restarts");
      esp_restart();
    },
    watch::restarts_asked
  };
  restart.start();
}

// How full the battery is changes slowly, and a charger is seen after a few seconds.
constexpr auto battery_looks_again = 5000 * ms;
crui::task<> follow_the_battery() {
  for (;;) {
    const auto now = board::battery_now();
    if (now) watch::set_battery(watch::battery_told{.percent = now->percent, .charging = now->charging});
    else watch::set_battery(std::nullopt);
    co_await crui::sleep(battery_looks_again);
  }
}

constexpr auto steps_look_again = 1000 * ms;
crui::task<> follow_the_steps() {
  for (;;) {
    watch::set_steps(board::steps_today());
    co_await crui::sleep(steps_look_again);
  }
}

}  // namespace

void say(std::string_view line) { std::printf("%.*s\n", static_cast<int>(line.size()), line.data()); }

// Once a minute the watch says how much of the chip's own RAM is free, of the part the radios and the card can
// use: a soak (tools/board_soak.py --least) follows the number, and a leak is a line that falls.
constexpr auto ram_is_said_again = 60'000 * ms;
crui::task<> say_the_ram() {
  for (;;) {
    co_await crui::sleep(ram_is_said_again);
    std::array<char, 40> line{};
    const int length = std::snprintf(line.data(), line.size(), "own RAM: %zu free", board::own_ram_free());
    say({line.data(), static_cast<std::size_t>(length)});
  }
}

// The wrist is read five times a second: a raised wrist lights the screen within a blink, and the chip is asked
// for six bytes. A line of the console (board::wrist_told) stands in for the chip while a tool drives the watch.
constexpr auto wrist_looks_again = 200 * ms;
constexpr crui::attention attention_of(board::wrist seen) {
  if (seen == board::wrist::away) return crui::attention::away;
  return seen == board::wrist::still ? crui::attention::still : crui::attention::looked_at;
}
void take_what_is_told(std::optional<board::wrist> told) {
  if (told) watch::rest.pretend(attention_of(*told));
  else watch::rest.stop_pretending();
}
constexpr std::string_view light_said(crui::screen_light level) {
  if (level == crui::screen_light::lit) return "screen: lit";
  return level == crui::screen_light::dim ? "screen: dim" : "screen: off";
}
crui::task<> follow_the_wrist() {
  std::optional<board::wrist> told;
  std::optional<crui::screen_light> said;
  for (;;) {
    if (const auto now = board::wrist_told(); now != told) take_what_is_told(told = now);
    if (const auto seen = board::wrist_now()) watch::rest.set_attention(attention_of(*seen));
    if (const auto level = watch::rest.level().get(); level != said) say(light_said(*(said = level)));
    co_await crui::sleep(wrist_looks_again);
  }
}

// What the chip's own RAM must keep free once all has started, of the part the radios and the card can use:
// 5,164 bytes were free then (2026-12-25), and half of it is the limit. A connection over Wi-Fi takes all but
// about 50 bytes of it while it lasts, so the number is read before the first one.
constexpr std::size_t least_own_ram = 2'500;

struct started {
  bool phone;
  bool speaker;
  bool net;
  bool clock;
  bool place;
  bool card;
  bool power;
  bool steps;
};

// The start as a scenario on the console, for the check after an install:
// tools/scenario_report.py --check --port <port> --restart --until start
void say_the_start(const started& did) {
  crui::scenario start{"start", &say};
  start.step("The watch starts its parts");
  start.expect("The link to the phone started", did.phone);
  start.expect("The speaker started", did.speaker);
  start.expect("Wi-Fi started", did.net);
  start.expect("The clock started", did.clock);
  start.expect("The receiver of the place started", did.place);
  start.expect("The battery is read", did.power);
  start.expect("The steps are counted", did.steps);
  start.measure("card", did.card ? 1 : 0, "present");
  const std::size_t free = board::own_ram_free();
  start.measure("own_ram_free", static_cast<long long>(free), "bytes");
  start.expect("The chip's own RAM keeps a reserve", free >= least_own_ram);
  start.done();
}

// ESP-IDF calls the program here, in a task of its own.
extern "C" void app_main() {
  static crui::application app{{.clock = &board::since_start}};
  static board::amoled_175 panel{app};
  if (!panel) return;
  crui::display* display = board::display_on(app, panel, crui::signal::dark);
  if (display == nullptr) return;
  static crui::encoder knob{*display, panel};  // before the widgets: they join its focus order
  static crui::touch finger{*display, panel};  // two fingers: the panel reads the chip's whole report
  static board::flash store{"settings"};
  watch::kept.street_names = watch::map_names::half_again;  // on this panel, until the wearer chooses
  static crui::keeper keeps{store, watch::kept};            // before the watch starts from them
  if (!watch::start(display->screen())) return;
  follow_the_switches(panel);
  follow_the_restart(keeps);
  const bool phone   = board::start_phone();
  const bool speaker = board::start_sound();
  const bool net     = board::start_net();
  if (!net) watch::set_no_wifi();
  watch::seed_the_dice(board::by_chance());
  const bool clock = board::start_clock();
  const bool place = board::start_place();
  const bool card  = board::start_card().has_value();
  follow_the_weather();
  follow_the_calendar();
  follow_the_map();
  follow_the_route();
  crui::spawn(follow_the_music(speaker, card));  // belongs to the whole program
  crui::spawn(follow_the_phone());
  const bool power = board::start_power();
  const bool steps = board::start_steps();
  if (power) crui::spawn(follow_the_battery());  // belongs to the whole program
  if (steps) crui::spawn(follow_the_steps());    // belongs to the whole program
  crui::spawn(follow_the_wrist());               // belongs to the whole program
  crui::spawn(follow_the_map_page());            // belongs to the whole program
  crui::spawn(say_the_ram());                    // belongs to the whole program
  say_the_start({.phone = phone, .speaker = speaker, .net = net, .clock = clock, .place = place, .card = card, .power = power, .steps = steps});
  app.run();
}
