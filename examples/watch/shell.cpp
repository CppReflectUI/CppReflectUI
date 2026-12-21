// The frame of the watch: it shows the page of the current screen, and a page slides in when the
// screen changes. The pages are defined in their own files, so none of their trees is compiled here.

#include "shell.hpp"

#include "design/design.hpp"
#include "design/fonts.hpp"
#include "screens/pages.hpp"
#include "state.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>

#include <utility>
#include <crui/look.hpp>
#include <crui/shown.hpp>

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
    current,
    {.enter = from_below, .leave = to_above, .enter_back = from_above, .leave_back = to_below},
    crui::is<screen::quick_settings>(quick_settings_page), crui::is<screen::map>(map_page),
    crui::is<screen::navigation>(navigation_page), crui::is<screen::map_options>(map_options_page),
    crui::is<screen::notification>(notification_page), crui::is<screen::media>(media_page),
    crui::is<screen::agenda>(agenda_page), crui::is<screen::weather>(weather_page),
    crui::is<screen::timer>(timer_page), crui::is<screen::stopwatch>(stopwatch_page),
    crui::is<screen::alarm>(alarm_page), crui::is<screen::torch>(torch_page),
    crui::is<screen::breath>(breath_page), crui::is<screen::water>(water_page),
    crui::is<screen::dice>(dice_page), crui::is<screen::sums>(sums_page),
    crui::is<screen::about>(about_page), crui::is<screen::home>(home),
    crui::is<screen::applications>(applications_page)
  )
);
//! [pages]

//! [edges]
// The two edges lie over every screen: a swipe down that starts at the top brings the quick
// settings, and a swipe up that starts at the bottom the face or the applications. What lies
// between them takes no finger, so the screen below gets it.
constexpr auto edges = crui::group(
  {.clickable = false, .scroll_dir = "none", .style = crui::look<"edges">},
  crui::group({
    .scroll_dir = "none",
    .style      = crui::look<"edge">,
    .on_swiped =
      [](crui::swipe way) {
        if (way == crui::swipe::down) from_the_top();
      },
  }),
  crui::group({
    .align      = "bottom_mid",
    .scroll_dir = "none",
    .style      = crui::look<"edge">,
    .on_swiped  = [](crui::swipe way) {
      if (way == crui::swipe::up) from_the_bottom();
    },
  })
);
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

}  // namespace

// The frame lives as long as the program. Its pages come from LVGL's heap: one block for two of
// them, since the shell cannot see their size.
bool start(crui::obj screen) {
  static auto frame  = crui::mount<ui>(screen);
  static auto swipes = crui::mount<edges>(screen);    // after the frame: they lie over it
  static auto over   = crui::mount<pairing>(screen);  // and the code over both
  return static_cast<bool>(frame) && static_cast<bool>(swipes) && static_cast<bool>(over);
}

bool rings_now() { return !muted.get() && (alarm_rings() || timer_is_up()); }

bool take_a_chime() { return std::exchange(chime_waits, false) && !muted.get(); }

}  // namespace watch
