// The music of the card: the MP3 files of /card/music, one after another through the speaker. A task of its
// own reads and decodes them, and the speaker's task plays what it hands over between the notes. It only
// reads the card. The console says counts, rates, times and free memory, never a title or a file's name.

#pragma once

#include "mp3_file.hpp"
#include "song_stream.hpp"

#include <chrono>
#include <optional>

namespace board {

// What plays.
struct music_now {
  song_text title;  // of the file's tag, else its name
  song_text artist;
  std::chrono::seconds played;
  std::chrono::seconds length;
  bool playing;
  std::int32_t song;  // song_id() of its file
};

// Reads which songs the mounted card has and starts the task that plays them, stopped at `from`, or at the first
// song when the card has that one no more. Call it after start_card() and start_sound(). False when there is no song, or no memory or speaker to play it.
bool start_music(song_place from = {});

// What plays now, or nothing when start_music() found no song.
std::optional<music_now> now_playing();

// Plays or pauses.
void play_music(bool on);

// Goes `steps` songs on, or back when it is negative.
void skip_songs(int steps);

}  // namespace board
