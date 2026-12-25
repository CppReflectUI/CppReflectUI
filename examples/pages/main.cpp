// Pages that follow a state: crui::shown shows the tree of the current page, sliding the new one in
// and the old one out, and crui::when a banner while the device is offline. The side bar sets the
// state; nothing else switches.

#include <crui/crui.hpp>
#include <crui/shown.hpp>

using namespace crui::units;

namespace {

//! [state]
enum class page { home, settings, about };
constinit crui::state<page> current{page::home};
constinit crui::state<bool> offline{false};
//! [state]

constexpr auto home =
  crui::column({.size = {240 * px, 200 * px}}, crui::label({.id = "greeting", .text = "Home"}));
constexpr auto settings = crui::column(
  {.size = {240 * px, 200 * px}}, crui::label({.text = "Settings"}),
  crui::slider({.id = "brightness", .ext_click_area = 20})
);
constexpr auto about =
  crui::column({.size = {240 * px, 200 * px}}, crui::label({.text = "Version 1.0"}));
constexpr auto offline_banner = crui::label({.text = "Offline"});

//! [on-shown]
// Called each time the home page is built, with a handle to it.
void greet(crui::held<home> page) { page->get<"greeting">().set({.text = "Welcome"}); }

// Called each time the home page comes to the front, after greet when it was just built.
int visits = 0;
void count_visit(crui::held<home>) { ++visits; }
//! [on-shown]

//! [transitions]
// Forward, to a page that comes later in the enum: the page slides in from the right, and the old
// one slides out to the left. Back, to a page that comes before it: the other way round.
constexpr auto slide_in  = crui::transition({.x = {240 * px, 0 * px}}, 250 * ms, crui::ease::out);
constexpr auto slide_out = crui::transition({.x = {0 * px, -240 * px}}, 250 * ms, crui::ease::in);
constexpr auto back_in   = crui::transition({.x = {-240 * px, 0 * px}}, 250 * ms, crui::ease::out);
constexpr auto back_out  = crui::transition({.x = {0 * px, 240 * px}}, 250 * ms, crui::ease::in);
//! [transitions]

//! [tree]
// The buttons that choose the page.
constexpr auto menu = crui::column(
  {.size = {80 * px, 240 * px}},
  crui::button(
    {.size = {80 * px, 48 * px}, .on_clicked = [] { current = page::home; }},
    crui::label({.align = "center", .text = "Home"})
  ),
  crui::button(
    {.size = {80 * px, 48 * px}, .on_clicked = [] { current = page::settings; }},
    crui::label({.align = "center", .text = "Settings"})
  ),
  crui::button(
    {.size = {80 * px, 48 * px}, .on_clicked = [] { current = page::about; }},
    crui::label({.align = "center", .text = "About"})
  )
);

// The page that follows `current`, and a banner above it while the device is offline.
constexpr auto pages = crui::shown(
  current, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out},
  crui::is<page::home>(home, {.on_shown = &greet, .on_front = &count_visit}),
  crui::is<page::settings>(settings), crui::is<page::about>(about)
);

constexpr auto content = crui::column(
  {.size = {240 * px, 240 * px}},
  crui::group({.size = {240 * px, 30 * px}}, crui::when(offline, offline_banner)),
  crui::group({.size = {240 * px, 200 * px}}, pages)
);

constexpr auto ui = crui::row({.size = {320 * px, 240 * px}}, menu, content);
//! [tree]

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;

  //! [switch]
  current = page::settings;  // the settings page is built before the next frame
  offline = true;
  app.advance(50 * ms), app.step();
  //! [switch]
  current = page::about;
  crui::settle();  // or at once, where code needs the new page in the same step
  current = page::home;
  app.advance(50 * ms), app.step();
  return visits == 2 ? 0 : 2;  // home was in front at the start and once more
}
