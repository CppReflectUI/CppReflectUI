// A host check of what the music task and the speaker share: the ring of samples, the mix down, which names
// are songs, their order and the steps through them.
#include "song_stream.hpp"

#include <array>
#include <cstdio>

namespace {

int failures = 0;
void check(bool ok, int line) {
  if (!ok) std::printf("song_stream.cpp:%d: check failed\n", line), ++failures;
}
#define CHECK(x) check((x), __LINE__)

void the_ring_keeps_the_order_across_its_end() {
  std::array<std::int16_t, 8> room{};
  board::sample_ring ring;
  ring.use(room);
  const std::array<std::int16_t, 6> first{1, 2, 3, 4, 5, 6}, second{7, 8, 9, 10, 11, 12};
  ring.write(first);
  CHECK(ring.free() == 2 && ring.written() == 6);
  CHECK(ring.readable(4).size() == 4 && ring.readable(4)[0] == 1);
  ring.consume(4);
  ring.write(second);
  CHECK(ring.free() == 0);
  // What lies in one piece ends at the room's end; the rest comes with the next call.
  CHECK(ring.readable(100).size() == 4 && ring.readable(100)[0] == 5);
  ring.consume(4);
  CHECK(ring.readable(100).size() == 4 && ring.readable(100)[0] == 9 && ring.readable(100)[3] == 12);
  ring.consume(4);
  CHECK(ring.empty() && ring.readable(100).empty());
}

void a_skip_throws_away_what_waits() {
  std::array<std::int16_t, 8> room{};
  board::sample_ring ring;
  ring.use(room);
  const std::array<std::int16_t, 3> old{1, 2, 3}, fresh{4, 5, 6};
  ring.write(old);
  ring.skip();
  const std::uint32_t song_from = ring.written();
  ring.write(fresh);
  CHECK(board::heard(ring.taken(), song_from) == 0);  // the song before has not left yet
  ring.obey_skips();
  CHECK(ring.taken() == song_from && ring.readable(8).size() == 3 && ring.readable(8)[0] == 4);
  ring.consume(2);
  CHECK(board::heard(ring.taken(), song_from) == 2);
  ring.obey_skips();  // asked once, obeyed once
  CHECK(ring.readable(8).size() == 1);
  // A read that ran past the mark is not read again.
  ring.skip();
  ring.write(old);
  ring.consume(ring.readable(8).size());
  ring.consume(ring.readable(8).size());
  const std::uint32_t read_to = ring.taken();
  ring.obey_skips();
  CHECK(ring.taken() == read_to && ring.empty() && ring.free() == room.size());
}

void two_channels_become_one() {
  const std::array<std::int16_t, 6> stereo{32767, 32767, -32768, -32768, 32767, -32768};
  std::array<std::int16_t, 3> mono{};
  CHECK(board::mix_down(stereo, 2, mono) == 3);
  CHECK(mono[0] == 32767 * board::loudest_sample / board::full_scale && mono[1] == -board::loudest_sample);
  CHECK(mono[2] == 0);
  std::array<std::int16_t, 4> in_place{100, 300, -200, -400};
  CHECK(board::mix_down(in_place, 2, std::span{in_place}.first(2)) == 2);
  CHECK(in_place[0] == 200 * board::loudest_sample / board::full_scale);
  CHECK(in_place[1] == -300 * board::loudest_sample / board::full_scale);
  const std::array<std::int16_t, 2> one{1000, 2000};
  CHECK(board::mix_down(one, 1, mono) == 2 && mono[1] == 2000 * board::loudest_sample / board::full_scale);
}

void the_playlist() {
  CHECK(board::is_song_name("a.mp3") && board::is_song_name("Some Song.MP3"));
  CHECK(!board::is_song_name("._a.mp3") && !board::is_song_name(".mp3") && !board::is_song_name("a.wav"));
  CHECK(!board::is_song_name("mp3") && !board::is_song_name("a.mp3.txt"));
  CHECK(board::comes_before("alpha.mp3", "Beta.mp3") && !board::comes_before("Beta.mp3", "alpha.mp3"));
  CHECK(board::comes_before("01.mp3", "02.mp3"));
  CHECK(board::stepped(0, 1, 3) == 1 && board::stepped(2, 1, 3) == 0 && board::stepped(0, -1, 3) == 2);
  CHECK(board::stepped(1, 7, 3) == 2 && board::stepped(1, -7, 3) == 0 && board::stepped(5, 1, 0) == 0);
}

}  // namespace

int main() {
  the_ring_keeps_the_order_across_its_end();
  a_skip_throws_away_what_waits();
  two_channels_become_one();
  the_playlist();
  return failures == 0 ? 0 : 1;
}
