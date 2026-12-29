#pragma once

// The user of the machine as the scenarios drive it: a finger that taps, holds, swipes and drags,
// and the places on the screen it aims at, found by what the user reads there.

#include "../design/design.hpp"
#include "../shell.hpp"

#include <crui/crui.hpp>
#include <crui/pointer.hpp>
#include <crui/scenario.hpp>

#include <string_view>

namespace coffee {

// What a journey is given: the display it reads and the finger it moves.
struct stage {
  crui::display& display;
  crui::pointer<>& finger;
};

// How far the test moves the clock at each step of the application, and how long the finger rests
// between two moves.
inline constexpr crui::duration tick = 10 * crui::ms;

// Long enough for a page to slide in and a button to take its new colour.
inline constexpr crui::duration settled = 600 * crui::ms;

// The middle of the label that shows `text`, or of nothing where no label does.
crui::point middle_of(const stage& user, std::string_view text);

// A place just left of the label that shows `text`: between a tile's photo and its words.
crui::point left_of(const stage& user, std::string_view text);

// Whether the user can read `text` on the screen.
bool reads(const stage& user, std::string_view text);

// The middle of the square button under the label `text`, `from_right` under its right end and
// otherwise under its left end. A button with an icon has no text to find it by.
crui::point button_under(const stage& user, std::string_view text, bool from_right);

// The middle of the square button at the right end of the line of the label `text`.
crui::point button_beside(const stage& user, std::string_view text);

// A finger goes down at `at` and lifts at once; the screen then settles.
crui::task<> tap(stage user, crui::point at);

// A finger stays at `at` for `time`, then lifts.
crui::task<> hold(stage user, crui::point at, crui::duration time);

// A finger goes down at `from`, moves to `from` plus `by` and lifts; the screen then settles.
crui::task<> drag(stage user, crui::point from, crui::point by);

}  // namespace coffee
