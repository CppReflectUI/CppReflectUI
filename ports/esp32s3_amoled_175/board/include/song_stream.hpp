// What the music task hands the speaker's task, and the rules of the playlist: a ring of samples between the
// two, the mix down to one channel, which names are songs and in what order, what a step through them lands
// on, and where the music goes on after a restart. It knows no board, so a host checks it (tests/song_stream.cpp).

#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace board {

// Samples from one task to one other. The one that writes may also ask for what is not read yet to be thrown
// away (a skip to another song). The counts only grow, and wrap round together.
class sample_ring {
 public:
  // The room's size must be a power of two, so that the counts can wrap.
  void use(std::span<std::int16_t> room) { room_ = room; }

  // For the writer.
  std::size_t free() const { return room_.size() - (written_.load() - taken_.load()); }
  std::uint32_t written() const { return written_.load(); }
  void write(std::span<const std::int16_t> samples) {
    const std::size_t count = std::min(samples.size(), free());
    const std::size_t at    = written_.load() % room_.size();
    const std::size_t first = std::min(count, room_.size() - at);
    std::ranges::copy(samples.first(first), room_.begin() + static_cast<std::ptrdiff_t>(at));
    std::ranges::copy(samples.subspan(first, count - first), room_.begin());
    written_.fetch_add(static_cast<std::uint32_t>(count));
  }
  void skip() {
    skip_to_.store(written_.load());
    skips_.fetch_add(1);
  }

  // For the reader.
  void obey_skips() {
    const std::uint32_t asked = skips_.load();
    if (asked == obeyed_) return;
    obeyed_ = asked;
    // Never back: a read that ran past the mark meanwhile stays read, or the writer's room would be wrong.
    const std::uint32_t mark = skip_to_.load();
    if (static_cast<std::int32_t>(mark - taken_.load()) > 0) taken_.store(mark);
  }
  // The next samples that lie in one piece, at most `most`; consume() then lets them go.
  std::span<std::int16_t> readable(std::size_t most) {
    const std::size_t waiting = written_.load() - taken_.load();
    const std::size_t at      = taken_.load() % room_.size();
    return room_.subspan(at, std::min({most, waiting, room_.size() - at}));
  }
  void consume(std::size_t count) { taken_.fetch_add(static_cast<std::uint32_t>(count)); }

  // For both.
  bool empty() const { return written_.load() == taken_.load(); }
  std::uint32_t taken() const { return taken_.load(); }

 private:
  std::span<std::int16_t> room_{};
  std::atomic<std::uint32_t> written_{0};
  std::atomic<std::uint32_t> taken_{0};
  std::atomic<std::uint32_t> skip_to_{0};
  std::atomic<std::uint32_t> skips_{0};
  std::uint32_t obeyed_ = 0;  // the reader's alone
};

// The song as the speaker's task sees it.
struct song_stream {
  sample_ring ring;
  std::atomic<std::uint32_t> rate{0};   // samples a second of what is in the ring
  std::atomic<bool> playing{false};     // the wearer wants to hear it
  std::atomic<bool> ending{true};       // no more is coming for now: an empty ring is no underrun
  std::atomic<std::uint32_t> underruns{0};
};

// The samples of one song that were heard: what left the ring since the song's first sample went in.
inline std::uint32_t heard(std::uint32_t taken, std::uint32_t song_from) {
  const auto since = static_cast<std::int32_t>(taken - song_from);
  return since < 0 ? 0 : static_cast<std::uint32_t>(since);  // the song before is still leaving
}

// Below full scale, so that the amplifier does not clip: the same height as the loudest note.
inline constexpr std::int32_t loudest_sample = 24'000;
inline constexpr std::int32_t full_scale     = 32'768;

// One channel from interleaved samples of one or two, in place or into `mono`; two are averaged, so that the
// sum cannot overflow. Returns the samples written.
inline std::size_t mix_down(std::span<const std::int16_t> in, unsigned channels, std::span<std::int16_t> mono) {
  const std::size_t count = std::min(in.size() / std::max(channels, 1U), mono.size());
  for (std::size_t i = 0; i < count; ++i) {
    const std::int32_t left  = in[i * channels];
    const std::int32_t right = channels > 1 ? in[i * channels + 1] : left;
    mono[i] = static_cast<std::int16_t>((left + right) / 2 * loudest_sample / full_scale);
  }
  return count;
}

inline char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

// Whether a file of this name is a song: it ends in ".mp3" and is no hidden file, such as the "._" files
// macOS leaves beside each file it copies.
inline bool is_song_name(std::string_view name) {
  constexpr std::string_view ending = ".mp3";
  if (name.size() <= ending.size() || name.front() == '.') return false;
  return std::ranges::equal(name.substr(name.size() - ending.size()), ending, {}, lower);
}

// The order of the playlist: by name, a capital as its small letter.
inline bool comes_before(std::string_view a, std::string_view b) {
  return std::ranges::lexicographical_compare(a, b, {}, lower, lower);
}

// The song `steps` on from the song `at` of `count`, or back when it is negative: after the last comes the first.
inline std::size_t stepped(std::size_t at, int steps, std::size_t count) {
  if (count == 0) return 0;
  const auto all = static_cast<std::int64_t>(count);
  return static_cast<std::size_t>(((static_cast<std::int64_t>(at) + steps) % all + all) % all);
}

// Where the music is: a song, and how far it was heard.
struct song_place {
  std::int32_t song = 0;  // song_id() of its file; 0 is no song
  std::chrono::seconds played{};
  bool operator==(const song_place&) const = default;
};

// A number for the name of a file (FNV-1a, 31 bits), never 0. It finds the song again when songs were added to
// the card, where its place in the list would not.
inline std::int32_t song_id(std::string_view name) {
  constexpr std::uint32_t start = 2'166'136'261, prime = 16'777'619, positive = 0x7fff'ffff;
  std::uint32_t id = start;
  for (const char c : name) id = (id ^ static_cast<std::uint8_t>(c)) * prime;
  id &= positive;
  return id == 0 ? 1 : static_cast<std::int32_t>(id);
}

// The byte from which a song goes on after `played`, between the first byte of its sound and the last. It is
// exact for a song of one bit rate and near for another, and a decoder finds the next frame from there.
inline std::uint64_t byte_at(std::uint64_t from, std::uint64_t to, std::chrono::milliseconds played,
                             std::chrono::milliseconds length) {
  if (to <= from || length.count() <= 0 || played.count() <= 0 || played >= length) return from;
  return from + static_cast<std::uint64_t>(static_cast<double>(to - from) * static_cast<double>(played.count()) /
                                           static_cast<double>(length.count()));
}

// How much of a song may be heard again after the power went.
inline constexpr std::chrono::seconds most_heard_again{60};

// Whether the place `now` is written over `kept`: another song, a pause, a step back, or a minute later. A song
// that plays moves all the time, and a flash wears with each write.
inline bool is_worth_keeping(const song_place& now, const song_place& kept, bool playing) {
  if (now == kept) return false;
  return now.song != kept.song || !playing || now.played < kept.played || now.played - kept.played >= most_heard_again;
}

}  // namespace board
