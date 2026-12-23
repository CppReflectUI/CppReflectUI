// Songs that come over the console and are kept on the card.

#pragma once

#include <string_view>

namespace board {

// Obeys a line that announces a song (tools/board_music.py sends it): takes the bytes that follow from the
// console, writes them to the card's `music` folder and checks them. The caller waits until the song is there,
// so the screen stands still meanwhile. The console says SONG-SEND for the first part and after each one kept,
// then SONG-KEPT, or SONG-REFUSED and why. A song that is on the card already is refused and left as it is, and
// one that does not arrive whole leaves nothing. False when the line announces no song.
bool take_a_song(std::string_view line);

}  // namespace board
