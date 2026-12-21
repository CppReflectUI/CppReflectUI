#pragma once

// What several screens share: which screen the watch shows, and what the wearer has set.
// A value that one screen alone uses lives in that screen's file.

#include <crui/crui.hpp>

#include <utility>

namespace watch {

//! [screens]
// The screens. The quick settings come down over any screen and the applications come up over the
// home screens, so they are the first and the last: a screen that is earlier in this list comes
// from above, and a later one from below.
enum class screen {
  quick_settings,
  map,
  navigation,
  map_options,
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
  about,
  home,
  applications
};

inline constinit crui::state<screen> current{screen::home};

// The home screens lie side by side: the notifications to the left of the face, the volume to its
// right. A swipe to the side goes from one to the next.
enum class beside { notifications, face, volume };

inline constinit crui::state<beside> side{beside::face};

// Goes `by` home screens on, or back when it is negative, and stays at the first and the last.
inline void go_on(int by) {
  const int last = std::to_underlying(beside::volume);
  const int to   = std::to_underlying(side.get()) + by;
  side           = static_cast<beside>(to < 0 ? 0 : to > last ? last : to);
}

// A swipe to the left shows the next home screen, as a page that is pushed away; one to the right
// the one before.
inline void swiped(crui::swipe way) {
  if (way == crui::swipe::left) go_on(1);
  if (way == crui::swipe::right) go_on(-1);
}

// A finger that swipes over a screen taps nothing on it: a page that takes the swipes, and does
// nothing with them, keeps the click of the release from what lies under the finger.
inline void not_a_tap(crui::swipe) {}

// The torch: a tile of the quick settings opens it, and it lights the whole face.
inline constinit crui::state torch_on{false};

// The screen the quick settings or the applications lie over: a swipe back shows it again.
inline constinit screen under = screen::home;

// Shows a screen in place of the one that stands. The torch goes out when its screen goes.
inline void show(screen next) {
  if (current.get() == screen::torch) torch_on = false;
  current = next;
}

inline void show_the_face() {
  side = beside::face;
  show(screen::home);
}

// A swipe down that starts at the top edge, on any screen: the quick settings come down over it.
// Over the applications it is the way back to the screen they were opened from.
inline void from_the_top() {
  const screen now = current.get();
  if (now == screen::quick_settings) return;
  if (now == screen::applications) return show(under);
  under = now;
  show(screen::quick_settings);
}

// A swipe up that starts at the bottom edge: an application gives way to the face, and the home
// screens to the applications. Over the quick settings it is the way back.
inline void from_the_bottom() {
  const screen now = current.get();
  if (now == screen::applications) return;
  if (now == screen::quick_settings) return show(under);
  if (now != screen::home) return show_the_face();
  under = screen::home;
  show(screen::applications);
}
//! [screens]

//! [state]
// The time of day and the date, as the watch shows them. The platform's clock writes them; here they stand still.
inline constinit crui::state<const char*> clock{"10:09"};
inline constinit crui::state<const char*> date{"THU 10 DEC"};

// The code a phone asks the wearer to type while the two pair, or nothing: the platform writes it.
inline constinit crui::state<const char*> pairing_code{""};

// What the quick settings switch for the whole watch. The platform follows them: the link to the
// phone, whether a new notification shows at once, and how bright the panel is.
inline constinit crui::state bluetooth_on{true};
inline constinit crui::state popups_on{true};

// The speaker is silent while this is on: no ring and no chime. A notification that is shown at
// once asks for a chime, which the platform takes.
inline constinit crui::state muted{false};
inline constinit bool chime_waits = false;

inline constexpr crui::counter brightest{3};
inline constinit crui::state brightness{brightest};

// One level brighter, and from the brightest to the dimmest.
inline void next_brightness() {
  brightness.update([](crui::counter level) {
    return crui::counter{level.value >= brightest.value ? 1 : level.value + 1};
  });
}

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
