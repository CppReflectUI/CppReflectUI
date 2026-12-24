// A die: a tap or a turn of the bezel rolls it. It tumbles through a few faces and stops on one.
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>
#include <crui/task.hpp>
#include <cstdint>

namespace watch {
namespace {

using namespace crui::units;

//! [dice]
constexpr int faces   = 6;
constexpr int tumbles = 6;
constinit crui::state face{crui::counter{1}};

// Marsaglia's xorshift for 32 bits, with its three shifts: the next of a row of numbers that looks
// like chance, and the same row for the same start (seed_the_dice).
constinit std::uint32_t chance = 2463534242u;
constexpr int shift_a = 13, shift_b = 17, shift_c = 5;
int next_face() {
  chance ^= chance << shift_a;
  chance ^= chance >> shift_b;
  chance ^= chance << shift_c;
  return static_cast<int>(chance % faces) + 1;
}

// The task belongs to the whole program: it ends by itself when the die lies still.
crui::task<> roll() {
  for (int i = 0; i < tumbles; ++i) {
    face = crui::counter{next_face()};
    co_await crui::sleep(*tok.duration.tumble);
  }
}

void rolled() { crui::spawn(roll()); }
void turned(crui::counter) { rolled(); }

constexpr auto dice = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &not_a_tap,
    .on_turned  = &turned,
  },
  now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "DICE", .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(face, "{}"), .style = reading_text}),
    crui::button(
      {.style = crui::look<"square-fill">, .on_clicked = &rolled},
      crui::label({.text = "ROLL", .style = label_text})
    )
  )
);
//! [dice]

}  // namespace

constinit const crui::page dice_page = crui::page_of<dice>;

int dice_face() { return face.get().value; }

// The row stays at 0 once it is there, so 0 is no start of one.
void seed_the_dice(std::uint32_t with) {
  if (with != 0) chance = with;
}

}  // namespace watch
