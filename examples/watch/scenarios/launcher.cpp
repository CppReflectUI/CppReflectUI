// The launcher: the bezel and a finger bring an application to the centre, a press opens it, and a
// swipe leaves. The one at the centre is the one whose name the wearer reads.

#include "journeys.hpp"

#include "../screens/apps.hpp"
#include "../screens/pages.hpp"

namespace watch::scenarios {

namespace {

// From the middle of a target to a point space-2 inside its edge.
constexpr int near_the_edge = tok.size.target->raw() / 2 - sig.space._2->raw();
// A flick of the grid: fast, and four reads long, which carries it two tiles on.
constexpr int flick_reads = 4;

crui::task<> pull(stage on, int across_by, int down_by) {
  co_await drag(on, {.from = centre, .across_by = across_by, .down_by = down_by, .pace = slow});
}

crui::task<> flick(stage on, int across_by) {
  co_await drag(on, {.from = centre, .across_by = across_by, .moves = flick_reads});
}

}  // namespace

crui::task<> an_application_comes_to_the_centre(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The watch shows the applications", nav.current() == screen::applications);
  s.expect("It opens with STOP at the centre", shows(on, "STOP"));
  s.step("Pull the grid down and to the left");
  co_await pull(on, -1, 1);
  s.expect("MUSIC is at the centre", shows(on, "MUSIC"));
  s.step("Turn the bezel a step");
  co_await turn(on, 1, sliding);
  s.expect("The grid is on its way to AGENDA", heading_application() == dates);
  co_await crui::sleep(settled);
  s.expect("AGENDA comes to the centre", shows(on, "AGENDA"));
  s.step("Turn a step back and tap the edge of the tile on the left");
  co_await turn(on, -1);
  co_await tap(on, {across / 2 - pitch + near_the_edge, across / 2});
  s.expect("The tile's edge is enough: MAP is at the centre", shows(on, "MAP"));
  s.done();
}

crui::task<> a_pull(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on, map);
  s.expect("MAP is at the centre", shows(on, "MAP"));
  s.step("Move a finger to the side at the top edge, which is no part of the grid");
  co_await drag(on, {.from = at_the_top, .across_by = -1});
  s.expect("Nothing moved", shows(on, "MAP"));
  s.step("Pull the grid to the right");
  co_await pull(on, 1, 0);
  s.expect("ALERTS, on the left, is at the centre", shows(on, "ALERTS"));
  s.step("Pull it back");
  co_await pull(on, -1, 0);
  s.expect("MAP is at the centre again", shows(on, "MAP"));
  s.expect("The pull opened nothing", nav.current() == screen::applications);
  s.done();
}

crui::task<> a_flick(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on, map);
  s.expect("MAP is at the centre", shows(on, "MAP"));
  s.step("Flick the grid to the left");
  co_await flick(on, -1);
  s.expect("A flick goes two tiles on, to AGENDA", shows(on, "AGENDA"));
  s.step("Flick it back");
  co_await flick(on, 1);
  s.expect("MAP is at the centre again", shows(on, "MAP"));
  s.expect("The flicks opened nothing", nav.current() == screen::applications);
  s.done();
}

crui::task<> open_and_leave(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on, torch);
  s.step("Press the bezel");
  co_await press_the_bezel(on);
  s.expect("The torch opens, lit", nav.current() == screen::torch && torch_is_on());
  s.step("Swipe up from the bottom edge, twice");
  co_await pull_up(on);
  s.expect("The first swipe shows the face", shows(on, date.get()) && side.get() == beside::face);
  co_await pull_up(on);
  s.expect("The second shows the applications", nav.current() == screen::applications);
  crui::track name{crui::widget_with_text(on.display, "TORCH")};
  s.step("Swipe down from the top edge");
  co_await pull_down(on, sliding);
  s.expect("The watch leaves for the face", nav.current() == screen::home);
  co_await crui::sleep(settled);
  s.expect("The face is on the screen", shows(on, date.get()) && side.get() == beside::face);
  s.expect("The applications left downward", name.moved().y > 0 && name.one_way());
  s.done();
}

// The swipe that brought the applications, made again: over them it means nothing, at rest and
// while they still come up. They are left the way they came, downward.
crui::task<> a_second_swipe_up_changes_nothing(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on);
  const picture at_first = picture_of(on);
  s.step("Swipe up from the bottom edge again");
  co_await pull_up(on);
  s.expect("The watch still shows the applications", nav.current() == screen::applications);
  s.expect("The screen looks as it did before", same(picture_of(on), at_first));
  s.step("Swipe down from the top edge");
  co_await pull_down(on);
  s.expect("The face is back", nav.current() == screen::home && shows(on, date.get()));
  s.step("Swipe up from the bottom edge, and again while the applications come up");
  co_await pull_up(on, sliding);
  co_await pull_up(on);
  s.expect("The watch shows the applications", nav.current() == screen::applications);
  s.expect("The face is gone", !shows(on, date.get()));
  s.done();
}

}  // namespace watch::scenarios
