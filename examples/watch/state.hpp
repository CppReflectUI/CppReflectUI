#pragma once

// What several screens share: which screen the watch shows, and what the wearer has set.
// A value that one screen alone uses lives in that screen's file.

#include <crui/crui.hpp>

#include <utility>

namespace watch {

//! [screens]
// The screens. The first four lie side by side, in the order a turn or a swipe goes through them;
// the others are opened from the applications and left by a swipe down.
enum class screen {
  face,
  quick_settings,
  volume,
  applications,
  navigation,
  map_options,
  messages,
  notification,
  media,
  agenda,
  weather,
  timer,
  stopwatch,
  alarm,
  torch,
  breath,
  water,
  dice,
  sums,
  about
};

inline constinit crui::state<screen> current{screen::face};

// The screens from the face to this one lie side by side; the ones after it are opened from the
// applications, and no swipe to the side or turn reaches them.
inline constexpr screen last_beside = screen::applications;

// Goes `by` screens on, or back when it is negative, and stays at the first and the last.
inline void go_on(int by) {
  const int last = std::to_underlying(last_beside);
  const int to   = std::to_underlying(current.get()) + by;
  current        = static_cast<screen>(to < 0 ? 0 : to > last ? last : to);
}

// A swipe to the left shows the next screen, as a page that is pushed away; one to the right the
// screen before.
inline void swiped(crui::swipe way) {
  if (way == crui::swipe::left) go_on(1);
  if (way == crui::swipe::right) go_on(-1);
}

// A swipe down leaves a screen that was opened from the applications. Such a screen may use a
// swipe to the side for itself, so that is not its way out.
inline void swiped_down(crui::swipe way) {
  if (way == crui::swipe::down) current = screen::applications;
}
//! [screens]

//! [state]
// The time of day and the date, as the watch shows them. The platform's clock writes them; here they stand still.
inline constinit crui::state<const char*> clock{"10:09"};
inline constinit crui::state<const char*> date{"THU 10 DEC"};

// The code a phone asks the wearer to type while the two pair, or nothing: the platform writes it.
inline constinit crui::state<const char*> pairing_code{""};

// The torch: a switch of the quick settings, and an application that lights the whole face.
inline constinit crui::state torch_on{false};

// The volume, in percent of the loudest.
inline constexpr crui::counter loudest{100};
inline constexpr crui::counter volume_step{5};

inline constinit crui::state volume{crui::counter{40}};

// Louder by `steps` steps, or quieter when it is negative, between silence and the loudest.
inline void turn_volume(crui::counter steps) {
  volume.update([&](crui::counter v) {
    const int to = v.value + steps.value * volume_step.value;
    return crui::counter{to < 0 ? 0 : to > loudest.value ? loudest.value : to};
  });
}
//! [state]

}  // namespace watch
