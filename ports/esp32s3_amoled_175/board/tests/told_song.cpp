// A host check of the line that announces a song. The header's static_asserts check each form; here the
// lines are read at run time.
#include "told_song.hpp"

#include <cstdio>
#include <string>

int main() {
  std::string line = "f 5151776 0a0b0c0d albinoni.mp3";
  const auto song  = board::read_told_song(line);
  if (!song || song->bytes != 5151776 || song->crc != 0x0A0B0C0D || song->name != "albinoni.mp3") return 1;
  line = "f 5151776 0a0b0c0d folder/albinoni.mp3";
  if (board::read_told_song(line)) return 2;
  line = "f 5151776 0a0b0c0d " + std::string(board::song_line::longest_name, 'a') + ".mp3";
  if (board::read_told_song(line)) return 3;
  line = "s";
  if (board::announces_a_song(line)) return 4;
  std::puts("ok");
  return 0;
}
