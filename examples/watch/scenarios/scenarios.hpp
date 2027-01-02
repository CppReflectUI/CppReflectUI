#pragma once

// The watch as its wearer meets it: each scenario is a task whose steps carry sentences. They run on a
// host, where `main.cpp` here moves the clock, and are written so that a board can run them in real
// time: a scenario waits with `crui::sleep`, moves a finger or the bezel, and looks at the display.
// What only the program that runs them can do is in the `stage`.

#include "../design/design.hpp"
#include "../shell.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/pointer.hpp>
#include <crui/scenario.hpp>
#include <crui/touch.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace watch::scenarios {

using namespace crui::units;

// What a scenario acts on: the application whose memory it reads, the display it looks at, the
// finger it moves, the bezel it turns and the panel two fingers touch.
struct stage {
  crui::application& app;
  crui::display& display;
  crui::pointer<>& finger;
  crui::encoder<>& knob;
  crui::touch<>& panel;
  void (*write_the_tiles)();  // the platform's part: the tiles of what the map now shows
  int (*pixel)(crui::point);  // the platform's part: a pixel of the screen, as RGB565 packs it
  // The platform's part: the bytes of the pixels the screen shows now, as its panel got them; empty before
  // the first frame. They stand until the application's next step.
  std::span<const std::byte> (*shown)();
  // The platform's part: how many frames its panel was handed since the start. Left out on a host, whose
  // clock is moved in steps: a count there says nothing about time.
  long long (*frames)() = nullptr;
};

// The watch as every scenario meets it: started on `screen`, with the sample messages, weather, day and
// calendar. False when the watch did not start.
bool start_the_watch(crui::obj screen);

// The contrast of the lightest and the darkest pixel of an area of the screen, in tenths, as WCAG 2.2 counts
// it (45 is 4.5 to 1).
int contrast_in_tenths(stage on, crui::area where);

struct entry {
  std::string_view name;  // names the test
  std::string_view title;
  crui::task<> (*run)(crui::scenario&, stage);
  std::string_view desk_only{};  // why it runs on the desk alone; empty when a device runs it too
};

// Every scenario of the watch: the journeys of journeys.hpp, in their order.
std::vector<entry> every_scenario();

// The time between two reads of a finger, past a slide of a page and past the theme's transition of a
// button, into such a slide, and past a glide of the map or of the launcher.
inline constexpr crui::duration one_read = 10 * ms;
constexpr crui::duration reads_of(int count) {
  return {static_cast<std::uint32_t>(count) * one_read.ms};
}
inline constexpr crui::duration settled = 400 * ms;
inline constexpr crui::duration sliding = 50 * ms;
inline constexpr crui::duration at_rest = 2000 * ms;

inline constexpr crui::point centre{across / 2, across / 2};
// The two edges of the face, where a swipe brings another screen.
inline constexpr crui::point at_the_top{across / 2, tok.layout.edge->raw() / 2};
inline constexpr crui::point at_the_bottom{across / 2, across - tok.layout.edge->raw() / 2};
// The way of one read of a moving finger, a quarter of Signal's target on.
inline constexpr int reads_a_target = 4;
inline constexpr int a_way_a_read   = sig.size.target->raw() / reads_a_target;
// The reads of a swipe: 72 px in all, past the 50 px from which LVGL calls a drag a swipe.
inline constexpr int swipe_reads = 6;
// A finger that moves fast takes one read for each move; a slow one rests for a few reads after
// each, so that it has no speed when it leaves.
inline constexpr int fast = 1;
inline constexpr int slow = 5;

// How a finger moves over the face: from where, by how many reads of way in each direction, and how fast.
struct stroke {
  crui::point from;
  int across_by        = 0;
  int down_by          = 0;
  int pace             = fast;
  int moves            = swipe_reads;
  crui::duration after = settled;
};

// The stroke as the library's finger goes it: a straight line of `moves` reads of way, a read of way in
// each `pace` reads of time. A slow finger rests at its end for as long as one of its reads of way took,
// so that it leaves with no speed.
constexpr crui::finger_stroke way_of(const stroke& how) {
  const int far = how.moves * a_way_a_read;
  return {
    .from  = how.from,
    .to    = {how.from.x + how.across_by * far, how.from.y + how.down_by * far},
    .takes = reads_of(how.moves * how.pace),
    .rests = reads_of(how.pace - fast),
  };
}
static_assert(
  way_of({.from = centre, .across_by = -1}).to.x == centre.x - swipe_reads * a_way_a_read
);
static_assert(way_of({.from = centre, .down_by = 1}).takes.ms == reads_of(swipe_reads).ms);
static_assert(way_of({.from = centre}).rests.ms == 0, "a fast finger leaves with its speed");
static_assert(way_of({.from = centre, .pace = slow, .moves = 2}).takes.ms == reads_of(2 * slow).ms);
static_assert(way_of({.from = centre, .pace = slow}).rests.ms == reads_of(slow - fast).ms);

// The wait after a finger, the bezel or a change the scenario made itself: the time given, for what the watch
// times itself, and then until the display shows what the watch has built. A board needs longer than a desk to
// bring a page, so a time alone looks at the page from before there. A scenario that gives a shorter time than
// `settled` looks while something still moves, and waits that time alone.
crui::task<> come_to_rest(stage on, crui::duration after = settled);
crui::task<> drag(stage on, stroke how);
crui::task<> tap(stage on, crui::point at);
// A swipe to the side from the middle of the face, left when `way` is negative.
crui::task<> swipe(stage on, int way, crui::duration after = settled);
// A swipe down that starts at the top edge, and one up that starts at the bottom edge.
crui::task<> pull_down(stage on, crui::duration after = settled);
crui::task<> pull_up(stage on, crui::duration after = settled);
// A finger that stays still until a menu opens, and then lifts.
crui::task<> press_long(stage on, crui::point at);
crui::task<> press_the_bezel(stage on);
// Turns the bezel by `steps` and waits until the watch is at rest.
crui::task<> turn(stage on, int steps, crui::duration after = settled);
// A tap on the middle of the label that shows `text`. A text the screen does not show is a failed
// expectation.
crui::task<> tap_on(crui::scenario& s, stage on, std::string_view text);

// Whether the wearer can read `text` on the screen.
bool shows(stage on, std::string_view text);
// The screen as a file of pixels, and whether two show the same.
// What the screen shows, as one number of all its pixels: two pictures are the same when no pixel differs,
// for all a scenario can tell. It is the panel's own frame, so a device compares what its wearer sees, and
// keeps no copy of the screen.
using picture = std::optional<std::uint64_t>;
picture picture_of(stage on);
// A screen that gave no picture is like nothing and unlike nothing: neither holds then.
bool same(const picture& a, const picture& b);
bool differ(const picture& a, const picture& b);

// Where a journey starts: the face, reached as the program reaches it; then the applications and the
// launcher turned back to its first one, and `further` on.
crui::task<> start_at_the_face(crui::scenario& s, stage on);
crui::task<> open_the_launcher(crui::scenario& s, stage on, int further = 0);
// The map, open, with a place told and its tiles written.
crui::task<> open_the_map(crui::scenario& s, stage on);

}  // namespace watch::scenarios
