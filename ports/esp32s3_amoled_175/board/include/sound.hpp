// The speaker of the board: the codec, its amplifier, and notes played one after another.

#pragma once

#include "song_stream.hpp"

#include <chrono>
#include <cstdint>
#include <span>

namespace board {

// One note: a pitch held for a time. A pitch of nothing is a rest.
struct note {
  std::uint16_t hertz;
  std::chrono::milliseconds lasts;
};

// How loud the speaker plays, in percent of what the codec gives.
struct loudness {
  std::uint8_t percent;
};

// The name of the task that plays, for whoever asks how much of its stack is left.
inline constexpr const char* speaker_task_name = "sound";

// Starts the codec and the task that plays. False when the codec does not answer; play() then does nothing.
bool start_sound();

// Plays the notes after those already asked for, and returns at once. The notes are copied: at most
// `most_notes` of one call are kept, and a call that finds the queue full is dropped.
inline constexpr std::size_t most_notes = 8;
void play(std::span<const note> notes, loudness how_loud);

// Ends the notes that play and forgets the ones that wait.
void hush();

// The song the speaker plays when no note is asked for: a note pauses it, and it goes on where it was. The
// stream lives as long as the program.
void play_song(song_stream& song);

// How loud the song is, or silent while `muted`.
void set_song_loudness(loudness how_loud, bool muted);

}  // namespace board
