// The frame of the watch: it shows the page of the current screen, and a page slides in when the
// screen changes. The pages are defined in their own files, so none of their trees is compiled here.

#include "shell.hpp"

#include "design/design.hpp"
#include "design/fonts.hpp"
#include "screens/pages.hpp"
#include "screens/running.hpp"
#include "state.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>

#include <crui/look.hpp>
#include <crui/navigator.hpp>
#include <crui/shown.hpp>
#include <crui/task.hpp>

#include <utility>

namespace watch {
namespace {

using namespace crui::units;

//! [pages]
// The home screens lie side by side. Going on, the new one slides in from the right and the old
// one out to the left; going back, the other way. The time and the curve are the token file's.
constexpr auto slide_in =
  crui::transition({.x = {across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto slide_out =
  crui::transition({.x = {0 * px, -across * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_in =
  crui::transition({.x = {-across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_out =
  crui::transition({.x = {0 * px, across * px}}, *tok.duration.enter, *tok.ease.out);

constexpr auto home = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">},
  crui::shown(
    side, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out},
    crui::is<beside::notifications>(messages_page), crui::is<beside::face>(face_page),
    crui::is<beside::volume>(volume_page)
  )
);

// Every other change is up or down. A later screen of the enum comes up from below and pushes
// the old one away upward; an earlier one comes down from above. So the quick settings, the
// first, always come down, and the applications, the last, always come up.
constexpr auto from_below =
  crui::transition({.y = {across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto to_above =
  crui::transition({.y = {0 * px, -across * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto from_above =
  crui::transition({.y = {-across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto to_below =
  crui::transition({.y = {0 * px, across * px}}, *tok.duration.enter, *tok.ease.out);

constexpr auto ui = crui::group(
  crui::shown(
    nav,
    {
      .back            = crui::swipe_from("bottom", tok.layout.edge),
      .enter           = from_below,
      .leave           = to_above,
      .enter_back      = from_above,
      .leave_back      = to_below,
      .on_back_at_home = &open_the_applications,
    },
    crui::is<screen::quick_settings>(quick_settings_page), crui::is<screen::map>(map_page),
    crui::is<screen::navigation>(navigation_page), crui::is<screen::map_options>(map_options_page),
    crui::is<screen::notification>(notification_page), crui::is<screen::media>(media_page),
    crui::is<screen::agenda>(agenda_page), crui::is<screen::weather>(weather_page),
    crui::is<screen::timer>(timer_page), crui::is<screen::stopwatch>(stopwatch_page),
    crui::is<screen::alarm>(alarm_page), crui::is<screen::torch>(torch_page),
    crui::is<screen::breath>(breath_page), crui::is<screen::water>(water_page),
    crui::is<screen::dice>(dice_page), crui::is<screen::sums>(sums_page),
    crui::is<screen::about>(about_page), crui::is<screen::wifi>(wifi_page),
    crui::is<screen::wifi_network>(wifi_network_page),
    crui::is<screen::wifi_password>(wifi_password_page), crui::is<screen::home>(home),
    crui::is<screen::applications>(applications_page, {.no_back_swipe = true})
  )
);
//! [pages]

//! [edges]
// The top edge lies over every screen: a swipe down that starts there brings the quick settings.
// The bottom edge, where the way back starts, is the navigator's own.
constexpr auto top_edge = crui::group({
  .scroll_dir = "none",
  .style      = crui::look<"edge">,
  .on_swiped  = [](crui::swipe way) {
    if (way == crui::swipe::down) from_the_top();
  },
});
//! [edges]

constinit crui::computed not_pairing{[](const char* code) { return *code == 0; }, pairing_code};

// While a phone pairs, its code covers whatever page is open.
constexpr auto pairing = crui::group(
  {.hidden = crui::bind(not_pairing), .scroll_dir = "none", .style = crui::look<"page">},
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "PAIR WITH IPHONE", .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(pairing_code), .style = distance_text}),
    crui::label({.text = "TYPE IT ON THE PHONE", .style = crui::look<"muted"> | label_text})
  )
);

// What asks for the wearer until it is answered: an alarm, a timer whose time is up, a phone that pairs.
bool the_watch_calls() { return alarm_calls.get() || timer_calls.get() || !not_pairing.get(); }
auto a_call_changes() {
  return crui::first(
    crui::changed(alarm_calls), crui::changed(timer_calls), crui::changed(pairing_code)
  );
}

// The screen comes back for a call, and stays lit until the last one is answered.
crui::task<> light_the_calls() {
  for (;;) {
    while (!the_watch_calls()) co_await a_call_changes();
    const auto lit = rest.hold();
    while (the_watch_calls()) co_await a_call_changes();
  }
}

// Whether the wearer chose to see the call that waits now: an alarm, or a timer whose time is up.
bool a_call_blinks() {
  return calls_by(kept.call.get(), call_by::blink) && (alarm_calls.get() || timer_calls.get());
}
auto a_blink_changes() {
  return crui::first(
    crui::changed(alarm_calls), crui::changed(timer_calls), crui::changed(kept.call)
  );
}

// The panel turns over between its two lights until the call is answered. The light stays on all that
// time, because light_the_calls holds it.
crui::task<> blink_the_calls() {
  for (;;) {
    while (!a_call_blinks()) co_await a_blink_changes();
    blink = blink_light::full;
    while (a_call_blinks()) {
      const auto woke = co_await crui::first(
        crui::sleep(*tok.duration.blink),
        crui::changed(alarm_calls),
        crui::changed(timer_calls),
        crui::changed(kept.call)
      );
      // Only the time turns the light over: a change that leaves the call blinking does not.
      if (woke == 0)
        blink = blink.get() == blink_light::full ? blink_light::low : blink_light::full;
    }
    blink = blink_light::none;
  }
}

// An earlier watch had a mute in place of a way to call. A watch that was muted stays silent: it calls with
// a blink. The old switch is then put off, so that the wearer's later choice holds.
void keep_the_mute() {
  if (!kept.muted.get()) return;
  kept.call  = call_by::blink;
  kept.muted = false;
}

}  // namespace

// The frame lives as long as the program. Its pages come from LVGL's heap: one block for two of
// them, since the shell cannot see their size.
bool start(crui::obj screen) {
  keep_the_mute();
  set_map_names(kept.street_names.get());
  set_the_timer();
  watch_for_the_alarm();
  follow_the_guidance();
  static auto frame  = crui::mount<ui>(screen);
  static auto swipes = crui::mount<top_edge>(screen);  // after the frame: it lies over it
  static auto over   = crui::mount<pairing>(screen);   // and the code over both
  rest.start(crui::display_of(screen));
  const bool lights = crui::spawn(light_the_calls(), screen);
  const bool blinks = crui::spawn(blink_the_calls(), screen);
  return static_cast<bool>(frame) && static_cast<bool>(swipes) && static_cast<bool>(over) &&
         lights && blinks;
}

bool rings_now() { return !speaker_silent() && (alarm_rings() || timer_is_up()); }

bool vibrates_now() {
  return calls_by(call_way.get(), call_by::vibration) && (alarm_rings() || timer_is_up());
}

bool take_a_chime() { return std::exchange(chime_waits, false) && !speaker_silent(); }

}  // namespace watch
