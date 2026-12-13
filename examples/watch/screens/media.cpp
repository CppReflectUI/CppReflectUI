// The player: the track, how far it has played, and one control. A press pauses and plays; a turn
// of the bezel is the next or the previous track, so no button is spent on it. The player writes
// how far a track has played; here it stands still.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <array>
#include <cstddef>

namespace watch {
namespace {

using namespace crui::units;

//! [player]
struct track {
  const char* title;
  const char* artist;
  const char* played;  // as the player shows it
  const char* length;
  crui::counter part;  // played, in percent of the length
};

constexpr std::array tracks{
  track{"NIGHT DRIVE", "The Low Tides", "1:44", "3:41", crui::counter{47}},
  track{"PAPER BOATS", "Mara Linn", "0:00", "4:02", crui::counter{0}},
  track{"NORTH LIGHT", "Hollow Pines", "0:00", "2:58", crui::counter{0}},
};
constexpr crui::counter whole_track{100};

constinit crui::state playing{true};
constinit crui::state chosen{crui::counter{0}};

constexpr const track& of(crui::counter c) { return tracks[static_cast<std::size_t>(c.value)]; }

constinit crui::computed title{[](crui::counter c) { return of(c).title; }, chosen};
constinit crui::computed artist{[](crui::counter c) { return of(c).artist; }, chosen};
constinit crui::computed played{[](crui::counter c) { return of(c).played; }, chosen};
constinit crui::computed length{[](crui::counter c) { return of(c).length; }, chosen};
constinit crui::computed part{[](crui::counter c) { return of(c).part; }, chosen};
constinit crui::computed paused{[](bool p) { return !p; }, playing};

// A step of the bezel is the next track, one back the previous; after the last comes the first.
void turn_track(crui::counter steps) {
  const int count = static_cast<int>(tracks.size());
  chosen.update([&](crui::counter c) {
    return crui::counter{((c.value + steps.value) % count + count) % count};
  });
}

constexpr auto player = crui::group(
  {.style = crui::look<"safe">}, crui::label({.text = crui::bind(title), .style = title_text}),
  crui::label({.text = crui::bind(artist), .style = crui::look<"muted"> | caption_text}),
  crui::bar({
    .range = {0, whole_track.value},
    .value = crui::bind(part),
    .style = crui::look<"track">,
  }),
  crui::group(
    {.height = crui::size_content, .style = crui::look<"times">},
    crui::label({.text = crui::bind(played), .style = crui::look<"muted"> | caption_text}),
    crui::label({.text = crui::bind(length), .style = crui::look<"muted"> | caption_text})
  ),
  // Filled while it plays, with the icon of what a press does.
  crui::button(
    {
      .checked    = crui::bind(playing),
      .style      = crui::look<"tile">,
      .on_clicked = [] { playing = !playing.get(); },
    },
    crui::icon<"pause">({.hidden = crui::bind(paused), .style = control_icons}),
    crui::icon<"play">({.hidden = crui::bind(playing), .style = control_icons})
  )
);
//! [player]

constexpr auto media = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &swiped_down,
    .on_turned  = &turn_track,
  },
  now, player
);

}  // namespace

bool music_plays() { return playing.get(); }
const char* track_title() { return title.get(); }

constinit const crui::page media_page = crui::page_of<media>;

}  // namespace watch
