// The frame of the watch: it shows the page of the current screen, and a page slides in when the
// screen changes. The pages are defined in their own files, so none of their trees is compiled here.

#include "shell.hpp"

#include "design/design.hpp"
#include "screens/pages.hpp"
#include "state.hpp"

#include <crui/crui.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [pages]
// Going on, the new page slides in from the right and the old one out to the left; going back, to
// an earlier screen of the enum, the other way. The time and the curve are the token file's.
constexpr auto slide_in =
  crui::transition({.x = {across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto slide_out =
  crui::transition({.x = {0 * px, -across * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_in =
  crui::transition({.x = {-across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_out =
  crui::transition({.x = {0 * px, across * px}}, *tok.duration.enter, *tok.ease.out);

// A screen opened from the applications comes up from below and pushes them away upward; a swipe
// down sends it back the way it came. The applications themselves still leave to the right when
// the volume comes back: an arm's way back is its own way forward unless it names one.
constexpr auto from_below =
  crui::transition({.y = {across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto to_below =
  crui::transition({.y = {0 * px, across * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto to_above =
  crui::transition({.y = {0 * px, -across * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto from_above =
  crui::transition({.y = {-across * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);

constexpr auto ui = crui::group(
  crui::shown(
    current, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out},
    crui::is<screen::face>(face_page), crui::is<screen::quick_settings>(quick_settings_page),
    crui::is<screen::volume>(volume_page),
    crui::is<screen::applications>(
      applications_page, {.leave = to_above, .enter_back = from_above, .leave_back = back_out}
    ),
    crui::is<screen::navigation>(navigation_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::map_options>(map_options_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::notification>(
      notification_page, {.enter = from_below, .leave_back = to_below}
    ),
    crui::is<screen::media>(media_page, {.enter = from_below, .leave_back = to_below}),
    crui::is<screen::agenda>(agenda_page, {.enter = from_below, .leave_back = to_below})
  )
);
//! [pages]

}  // namespace

// The frame lives as long as the program. Its pages come from LVGL's heap: one block for two of
// them, since the shell cannot see their size.
bool start(crui::obj screen) {
  static auto frame = crui::mount<ui>(screen);
  return static_cast<bool>(frame);
}

}  // namespace watch
