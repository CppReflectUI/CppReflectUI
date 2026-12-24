#include "follow_music.hpp"

#include "drawable.hpp"
#include "screens/pages.hpp"
#include "state.hpp"

#include <crui/crui.hpp>
#include <crui/keep.hpp>
#include <flash.hpp>
#include <music.hpp>
#include <song_stream.hpp>
#include <sound.hpp>

#include <chrono>
#include <cstdint>
#include <limits>

namespace {

using crui::ms;

// Soon enough for a press of the button to be heard as it is made.
constexpr auto looks_again = 100 * ms;

// Where the music was, so that it goes on there after a restart, paused.
struct place_kept {
  crui::state_between<crui::counter, 0, std::numeric_limits<std::int32_t>::max()> song{crui::counter{0}};
  crui::state_between<crui::counter, 0, std::numeric_limits<std::int32_t>::max()> second{crui::counter{0}};
};
constinit place_kept kept;

board::song_place kept_place() { return {.song = kept.song.get().value, .played = std::chrono::seconds{kept.second.get().value}}; }

void keep(const board::music_now& now) {
  const board::song_place here{.song = now.song, .played = now.played};
  if (!board::is_worth_keeping(here, kept_place(), now.playing)) return;
  kept.song   = crui::counter{here.song};
  kept.second = crui::counter{static_cast<int>(here.played.count())};
}

void tell(const board::music_now& now) {
  board::song_text title{}, artist{};
  drawable(now.title.data(), title);
  drawable(now.artist.data(), artist);
  watch::set_music({.title   = title.data(),
                    .artist  = artist.data(),
                    .played  = now.played,
                    .length  = now.length,
                    .playing = now.playing});
}

void obey_the_wearer() {
  const watch::music_wishes wished = watch::take_music_wishes();
  if (wished.play) board::play_music(*wished.play);
  if (wished.steps != 0) board::skip_songs(wished.steps);
  board::set_song_loudness({static_cast<std::uint8_t>(watch::kept.volume.get().value)}, watch::kept.muted.get());
}

}  // namespace

crui::task<> follow_the_music(bool speaker, bool card) {
  static board::flash store{"music"};
  static crui::keeper keeps{store, kept};
  if (!speaker || !card || !board::start_music(kept_place())) {
    watch::set_no_music();
    co_return;
  }
  for (;;) {
    obey_the_wearer();
    if (const auto now = board::now_playing()) {
      tell(*now);
      keep(*now);
    }
    co_await crui::sleep(looks_again);
  }
}
