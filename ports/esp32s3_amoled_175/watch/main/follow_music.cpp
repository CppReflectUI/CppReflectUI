#include "follow_music.hpp"

#include "drawable.hpp"
#include "screens/pages.hpp"
#include "state.hpp"

#include <crui/crui.hpp>
#include <music.hpp>
#include <sound.hpp>

namespace {

using crui::ms;

// Soon enough for a press of the button to be heard as it is made.
constexpr auto looks_again = 100 * ms;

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
  if (!speaker || !card || !board::start_music()) {
    watch::set_no_music();
    co_return;
  }
  for (;;) {
    obey_the_wearer();
    if (const auto now = board::now_playing()) tell(*now);
    co_await crui::sleep(looks_again);
  }
}
