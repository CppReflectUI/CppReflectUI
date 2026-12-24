// The player: the track, how far it has played, and one control. A press pauses and plays, and a swipe
// to the side is the next or the previous track, so no button is spent on it. The ring is the volume,
// which takes the turns of the bezel. A platform that plays
// music tells the page what plays and takes the wearer's wishes; without one the page shows tracks of
// its own, which stand still.

#include "now.hpp"
#include "pages.hpp"
#include "running.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>
#include <crui/task.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <utility>

namespace watch {
namespace {

using namespace crui::units;
using namespace std::chrono_literals;

// A title and an artist are one line each, in the middle of the column.
constexpr auto centred     = crui::style({.text_align = "center"});
constexpr auto one_title   = title_text | centred;
constexpr auto one_caption = crui::look<"muted"> | caption_text | centred;

//! [player]
// sample: begin
// The tracks of a watch with no platform.
constexpr std::array tracks{
  music_told{"NIGHT DRIVE", "The Low Tides", 104s, 221s, true},
  music_told{"PAPER BOATS", "Mara Linn", 0s, 242s, true},
  music_told{"NORTH LIGHT", "Hollow Pines", 0s, 178s, true},
};
constexpr crui::counter whole_track{100};

// The page's own copy of the texts, which it shows: a platform's are its own to write again.
constexpr std::size_t text_bytes = 128;
constexpr std::size_t time_bytes = 24;
constinit std::array<char, text_bytes> title_text_shown{"NIGHT DRIVE"};
constinit std::array<char, text_bytes> artist_text_shown{"The Low Tides"};
constinit std::array<char, time_bytes> played_shown{"1:44"};
constinit std::array<char, time_bytes> length_shown{"3:41"};
// sample: end

constinit crui::state<const char*> title{title_text_shown.data()};
constinit crui::state<const char*> artist{artist_text_shown.data()};
constinit crui::state<const char*> length{length_shown.data()};
constinit crui::state part{crui::counter{47}};  // played, in percent of the length
constinit crui::state silent{false};            // the platform found no music
constinit crui::state heard{true};  // and the other way round, for what only a track has
constinit crui::computed paused{[](bool p) { return !p; }, song_plays};

constinit std::size_t chosen    = 0;  // of the page's own tracks
constinit bool told_by_platform = false;
constinit music_wishes wished{};

// Writes `text` into the copy and tells the label, only when it changed. A text that does not fit is cut at
// a whole character.
void show_text(
  crui::state<const char*>& label, std::array<char, text_bytes>& copy, std::string_view text
) {
  std::size_t count = std::min(text.size(), copy.size() - 1);
  while (count < text.size() && count > 0 && (text[count] & 0xc0) == 0x80) --count;
  if (std::string_view{copy.data()} == text.substr(0, count)) return;
  std::memcpy(copy.data(), text.data(), count);
  copy[count] = 0;
  label       = copy.data();
}

// Minutes and seconds, or a dash for a length that nothing says.
void show_time(
  crui::state<const char*>& label, std::array<char, time_bytes>& copy, std::chrono::seconds time,
  bool known
) {
  std::array<char, time_bytes> next{"-:--"};
  const long all = std::chrono::duration<long>{time}.count();
  if (known) std::snprintf(next.data(), next.size(), "%ld:%02ld", all / 60, all % 60);
  if (std::strcmp(copy.data(), next.data()) == 0) return;
  copy  = next;
  label = copy.data();
}

//! [kept-on-the-face]
// How long the face shows a song that is paused.
constexpr crui::duration kept_on_the_face = 300 * crui::sec;

// A song that plays again before the time is over stays. The task belongs to the whole program: the
// player is away by then.
crui::task<> leave_the_face() {
  const auto over = co_await crui::first(
    crui::sleep(kept_on_the_face).then([] { return true; }),
    crui::changed(song_plays).then([] { return false; })
  );
  if (over) song_on_the_face = false;
}

void play_or_pause(bool plays) {
  if (plays == song_plays.get()) return;
  song_plays = plays;
  if (plays)
    song_on_the_face = true;
  else
    crui::spawn(leave_the_face());
}
//! [kept-on-the-face]

void show(const music_told& track) {
  const bool known = track.length > 0s;
  silent           = false;
  heard            = true;
  show_text(title, title_text_shown, *track.title != 0 ? track.title : "UNKNOWN TRACK");
  show_text(artist, artist_text_shown, track.artist);
  show_time(song_played, played_shown, track.played, true);
  show_time(length, length_shown, track.length, known);
  const auto done =
    known ? std::min(track.played, track.length) * whole_track.value / track.length : 0;
  part = crui::counter{static_cast<int>(done)};
  play_or_pause(track.playing);
}

// `by` tracks on, or back when it is negative; after the last comes the first.
void skip(int by) {
  if (told_by_platform) {
    wished.steps += by;
    return;
  }
  const int count = static_cast<int>(tracks.size());
  chosen = static_cast<std::size_t>(((static_cast<int>(chosen) + by) % count + count) % count);
  music_told next = tracks[chosen];
  next.playing    = song_plays.get();
  show(next);
}

// A swipe to the left is the next track, one to the right the track before.
void swiped_aside(crui::swipe way) {
  if (silent.get()) return;
  if (way == crui::swipe::left) skip(1);
  if (way == crui::swipe::right) skip(-1);
}

void press_play() {
  play_or_pause(!song_plays.get());
  if (told_by_platform) wished.play = song_plays.get();
}

constexpr auto player = crui::group(
  {.style = crui::look<"safe">},
  crui::label(
    {.height    = *tok.size.title_line,
     .long_mode = "dots",
     .text      = crui::bind(title),
     .width     = 100 * pct,
     .style     = one_title}
  ),
  crui::label({
    .height    = *tok.size.caption_line,
    .long_mode = "dots",
    .text      = crui::bind(artist),
    .width     = 100 * pct,
    .style     = one_caption,
  }),
  crui::label({
    .hidden = crui::bind(heard),
    .text   = "Copy MP3 files into the music folder of the card.",
    .width  = 100 * pct,
    .style  = message_body | centred,
  }),
  crui::bar({
    .hidden = crui::bind(silent),
    .range  = {0, whole_track.value},
    .value  = crui::bind(part),
    .style  = crui::look<"track">,
  }),
  crui::group(
    {.height = crui::size_content, .hidden = crui::bind(silent), .style = crui::look<"times">},
    crui::label({.text = crui::bind(song_played), .style = crui::look<"muted"> | caption_text}),
    crui::label({.text = crui::bind(length), .style = crui::look<"muted"> | caption_text})
  ),
  // Filled while it plays, with the icon of what a press does.
  crui::button(
    {
      .checked    = crui::bind(song_plays),
      .hidden     = crui::bind(silent),
      .style      = crui::look<"tile">,
      .on_clicked = &press_play,
    },
    crui::icon<"pause">({.hidden = crui::bind(paused), .style = control_icons}),
    crui::icon<"play">({.hidden = crui::bind(song_plays), .style = control_icons})
  )
);
//! [player]

// The volume, as on its own page.
constexpr auto volume_ring = crui::arc({
  .bg_angles = {0 * crui::deg, 360 * crui::deg},
  .clickable = false,
  .range     = {0, loudest.value},
  .rotation  = 270 * crui::deg,
  .value     = crui::bind(kept.volume),
  .style     = crui::look<"ring"> | crui::style({.arc_rounded = false}) |
           crui::on("indicator", {.arc_rounded = false}),
});

constexpr auto media = crui::group(
  {
    .scroll_dir = "none",
    .style      = crui::look<"page">,
    .on_swiped  = &swiped_aside,
    .on_turned  = &turn_volume,
  },
  volume_ring, now, player
);

}  // namespace

bool music_plays() { return song_plays.get(); }
const char* track_title() { return title.get(); }

void set_music(const music_told& told) {
  told_by_platform = true;
  // A press that the platform has not taken yet stands.
  music_told shown = told;
  shown.playing    = wished.play.value_or(told.playing);
  show(shown);
}

void set_no_music() {
  told_by_platform = true;
  wished           = {};
  silent           = true;
  heard            = false;
  play_or_pause(false);
  song_on_the_face = false;
  show_text(title, title_text_shown, "NO MUSIC");
  show_text(artist, artist_text_shown, "");
}

music_wishes take_music_wishes() { return std::exchange(wished, {}); }

constinit const crui::page media_page = crui::page_of<media>;

}  // namespace watch
