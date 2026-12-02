// The frame of the machine: it shows the page of the current screen, and a page slides in when the
// screen changes. The pages are defined in their own files, so none of their trees is compiled here.

#include "shell.hpp"

#include "design/design.hpp"
#include "screens/brewing.hpp"
#include "screens/cup.hpp"
#include "screens/drinks.hpp"
#include "screens/enjoy.hpp"
#include "screens/service.hpp"
#include "state.hpp"

#include <crui/crui.hpp>
#include <crui/shown.hpp>

namespace coffee {
namespace {

using namespace crui::units;

//! [pages]
// Going on, the new page slides in from the right and the old one out to the left; going back, to
// an earlier screen of the enum, the other way. The time and the curve are the token file's.
constexpr auto slide_in =
  crui::transition({.x = {width * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto slide_out =
  crui::transition({.x = {0 * px, -width * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_in =
  crui::transition({.x = {-width * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_out =
  crui::transition({.x = {0 * px, width * px}}, *tok.duration.enter, *tok.ease.out);

// The service page lies above the drinks: it comes down from the top and goes back up.
constexpr auto from_top =
  crui::transition({.y = {-height * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto to_top =
  crui::transition({.y = {0 * px, -height * px}}, *tok.duration.enter, *tok.ease.out);

constexpr auto ui = crui::group(
  crui::shown(
    current, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out},
    crui::is<screen::service>(service_page, {.enter = from_top, .leave = to_top}),
    crui::is<screen::drinks>(drinks_page), crui::is<screen::your_cup>(cup_page),
    crui::is<screen::brewing>(brewing_page), crui::is<screen::enjoy>(enjoy_page)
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

}  // namespace coffee
