// The speaker of the board: the codec, its amplifier, and notes played one after another.

#pragma once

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

// Starts the codec and the task that plays. False when the codec does not answer; play() then does nothing.
bool start_sound();

// Plays the notes after those already asked for, and returns at once. The notes are copied: at most
// `most_notes` of one call are kept, and a call that finds the queue full is dropped.
inline constexpr std::size_t most_notes = 8;
void play(std::span<const note> notes, loudness how_loud);

// Ends what plays and forgets what waits.
void hush();

}  // namespace board
