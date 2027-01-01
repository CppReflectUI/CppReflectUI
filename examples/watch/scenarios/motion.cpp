// What moves under a finger, and how many frames a second the device drew while it moved. A host steps its
// clock and hands no frames to a panel, so there the journey checks only that each thing moved.

#include "scenarios.hpp"
#include "../screens/pages.hpp"

namespace watch::scenarios {

namespace {

// A motion has ended when no frame came for this long.
constexpr crui::duration no_frame_for = 150 * ms;
// A motion that has not ended by then is given up.
constexpr crui::duration at_most = 2000 * ms;
// A motion that is drawn at all shows more than its first and last frame.
constexpr long long more_than_its_ends = 2;
constexpr long long ms_a_second        = 1000;

// The frames of one motion, and when the first and the last of them came. The pace is counted between those
// two, so neither the time before the screen began to move nor the rest after it is in it.
struct motion {
  stage on;
  long long before    = on.frames != nullptr ? on.frames() : 0;
  unsigned pictures   = on.display.pictures_shown();
  std::uint32_t began = crui::now().ms;
  long long last      = before;
  std::uint32_t first = began;
  std::uint32_t at    = began;

  void look() {
    if (on.frames == nullptr || on.frames() == last) return;
    if (last == before) first = crui::now().ms;
    last = on.frames();
    at   = crui::now().ms;
  }
  bool rests() const { return crui::now().ms - at > no_frame_for.ms; }
  long long frames() const { return last - before; }
  long long waited() const { return first - began; }
  long long a_second() const {
    return at == first ? 0 : (frames() - 1) * ms_a_second / (at - first);
  }
  bool as_pictures() const { return on.display.pictures_shown() > pictures; }
};

// The watch's finger, with a look at the frames at each of its moves.
struct followed_finger {
  motion& seen;
  void press(crui::point at) { seen.on.finger.press(at); }
  void move(crui::point to) {
    seen.on.finger.move(to);
    seen.look();
  }
  void release() { seen.on.finger.release(); }
};

// Moves the finger and follows the frames until the screen rests.
crui::task<> follow(motion& seen, stroke how) {
  followed_finger finger{seen};
  co_await crui::drag(finger, way_of(how));
  co_await crui::sleep(one_read);
  seen.look();
  while (!seen.rests() && crui::now().ms - seen.began < at_most.ms) {
    co_await crui::sleep(one_read);
    seen.look();
  }
  co_await come_to_rest(seen.on);
}

void say_the_pace(
  crui::scenario& s, const motion& seen, std::string_view frames, std::string_view before,
  std::string_view pace
) {
  if (seen.on.frames == nullptr) return;
  s.measure(frames, seen.frames(), "frames");
  s.measure(before, seen.waited(), "ms");
  s.measure(pace, seen.a_second(), "frames a second");
  s.expect("The screen was drawn while it moved", seen.frames() > more_than_its_ends);
}

// A page change on a display with room for pictures must slide as pictures: redrawn by LVGL it still
// arrives, at less than half the pace, and nothing else says so.
void say_it_slid_as_pictures(crui::scenario& s, const motion& seen) {
  if (!seen.on.display.slides_pictures()) return;
  s.expect("The pages slid as pictures", seen.as_pictures());
}

}  // namespace

crui::task<> what_moves_under_a_finger(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Swipe the face away to the left");
  motion page{on};
  co_await follow(page, {.from = centre, .across_by = -1});
  s.expect("The volume slid in", side.get() == beside::volume);
  say_the_pace(s, page, "frames of the slide", "before the slide's first frame", "the slide");
  say_it_slid_as_pictures(s, page);
  co_await swipe(on, 1);

  s.step("Swipe up from the bottom edge");
  motion up{on};
  co_await follow(up, {.from = at_the_bottom, .down_by = -1});
  s.expect("The applications came up", nav.current() == screen::applications);
  say_the_pace(
    s,
    up,
    "frames of the page coming up",
    "before the first frame of the page coming up",
    "the page coming up"
  );
  say_it_slid_as_pictures(s, up);

  co_await open_the_launcher(s, on, 0);
  s.step("Drag the grid of applications slowly to the left");
  motion grid{on};
  co_await follow(grid, {.from = centre, .across_by = -1, .pace = slow});
  s.expect("The launcher stays", nav.current() == screen::applications);
  say_the_pace(s, grid, "frames of the grid", "before the grid's first frame", "the grid");

  co_await open_the_map(s, on);
  s.step("Drag the map slowly to the left");
  const map_point home = map_centre();
  motion map{on};
  co_await follow(map, {.from = centre, .across_by = -1, .pace = slow});
  s.expect("The map moved", map_centre().x != home.x);
  say_the_pace(s, map, "frames of the map", "before the map's first frame", "the map");
  s.done();
}

}  // namespace watch::scenarios
