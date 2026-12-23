// A host check of the reading of MP3 files: every byte here is made up, and written and read at run time.
#include "mp3_file.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace std::chrono_literals;
using bytes = std::vector<std::uint8_t>;

int failures = 0;
void check(bool ok, int line) {
  if (!ok) std::printf("mp3_file.cpp:%d: check failed\n", line), ++failures;
}
#define CHECK(x) check((x), __LINE__)

class in_memory final : public board::file_bytes {
 public:
  explicit in_memory(const bytes& all) : all_(all) {}
  std::size_t read(std::uint64_t at, std::span<std::uint8_t> to) override {
    if (at >= all_.size()) return 0;
    const std::size_t count = std::min<std::size_t>(to.size(), all_.size() - at);
    std::copy_n(all_.begin() + static_cast<std::ptrdiff_t>(at), count, to.begin());
    return count;
  }

 private:
  const bytes& all_;
};

auto read(const bytes& file) {
  in_memory source{file};
  return board::read_mp3(source, file.size());
}

void add(bytes& to, const bytes& more) { to.insert(to.end(), more.begin(), more.end()); }
bytes of(std::string_view text) { return {text.begin(), text.end()}; }

// MPEG 1, Layer III, 128 kbit/s, 44.1 kHz, stereo: 417 bytes a frame.
constexpr std::size_t frame_bytes = 417;
bytes frame() {
  bytes out(frame_bytes, 0);
  out[0] = 0xff, out[1] = 0xfb, out[2] = 0x90, out[3] = 0x00;
  return out;
}
bytes frames(int count) {
  bytes out;
  for (int i = 0; i < count; ++i) add(out, frame());
  return out;
}

bytes sizes(std::uint32_t size, int bits) {
  bytes out(4);
  for (int i = 3; i >= 0; --i, size >>= bits) out[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(size & ((1U << bits) - 1));
  return out;
}

bytes tag_frame(std::string_view id, const bytes& data, int version, std::uint8_t format = 0) {
  bytes out = of(id);
  add(out, sizes(static_cast<std::uint32_t>(data.size()), version == 4 ? 7 : 8));
  add(out, {0, format});
  add(out, data);
  return out;
}

bytes tagged(int version, const bytes& content, std::uint8_t flags = 0) {
  bytes out = of("ID3");
  add(out, {static_cast<std::uint8_t>(version), 0, flags});
  add(out, sizes(static_cast<std::uint32_t>(content.size()), 7));
  add(out, content);
  return out;
}

bytes encoded(std::uint8_t encoding, const bytes& text) {
  bytes out{encoding};
  add(out, text);
  return out;
}

std::string_view text(const board::song_text& t) { return t.data(); }

void a_tag_of_each_encoding() {
  for (const int version : {3, 4}) {
    bytes content = tag_frame("TIT2", encoded(0, of("Za\xf3\x62")), version);  // Latin-1
    add(content, tag_frame("APIC", bytes(3000, 7), version));                  // a cover, passed over
    add(content, tag_frame("TPE1", encoded(1, {0xff, 0xfe, 'L', 0, 0x42, 0x01, 0, 0}), version));
    content.resize(content.size() + 64, 0);  // padding
    bytes file = tagged(version, content);
    const std::size_t sound = file.size();
    add(file, frames(10));
    const auto facts = read(file);
    CHECK(facts.has_value());
    if (!facts) continue;
    CHECK(text(facts->title) == "Za\xc3\xb3\x62" && text(facts->artist) == "L\xc5\x82");
    CHECK(facts->sound_from == sound && facts->sound_to == file.size());
    // 10 frames of 417 bytes at 128 kbit/s.
    CHECK(facts->length == std::chrono::milliseconds{10 * frame_bytes * 8 / 128});
  }
  bytes content = tag_frame("TIT2", encoded(2, {0x01, 0x41, 0xd8, 0x3c, 0xdf, 0xb5}), 4);  // UTF-16BE, a pair
  add(content, tag_frame("TPE1", encoded(3, of("\xc5\x9b" "pie\xc5\x84")), 4));
  bytes file = tagged(4, content);
  add(file, frames(3));
  const auto facts = read(file);
  CHECK(facts && text(facts->title) == "\xc5\x81\xf0\x9f\x8e\xb5");
  CHECK(facts && text(facts->artist) == "\xc5\x9b" "pie\xc5\x84");
}

void a_long_text_is_cut_at_a_whole_character() {
  bytes many{3};
  for (int i = 0; i < 200; ++i) add(many, of("\xc5\x82"));
  bytes file = tagged(4, tag_frame("TIT2", many, 4));
  add(file, frames(2));
  const auto facts = read(file);
  CHECK(facts && text(facts->title).size() == 126);  // 63 letters of two bytes, and the zero
}

void unsynchronised_frames_of_2_4() {
  bytes file = tagged(4, tag_frame("TIT2", {0, 'a', 0xff, 0x00, 'b'}, 4, 0x02));
  add(file, frames(2));
  const auto facts = read(file);
  CHECK(facts && text(facts->title) == "a\xc3\xbf" "b");
}

void the_old_tag_at_the_end() {
  bytes file = frames(4);
  bytes old(128, 0);
  const bytes mark = of("TAG"), title = of("Old title"), artist = of("Someone    ");
  std::ranges::copy(mark, old.begin());
  std::ranges::copy(title, old.begin() + 3);
  std::ranges::copy(artist, old.begin() + 33);
  add(file, old);
  const auto facts = read(file);
  CHECK(facts && text(facts->title) == "Old title" && text(facts->artist) == "Someone");
  CHECK(facts && facts->sound_to == file.size() - 128);
}

void a_counted_length() {
  bytes first = frame();
  const bytes xing = of("Xing");
  std::ranges::copy(xing, first.begin() + 36);
  first[43] = 1;                        // the flag: a count of frames follows
  first[46] = 0x03, first[47] = 0xe8;   // 1000 frames
  add(first, frames(2));
  const auto facts = read(first);
  CHECK(facts && facts->length == std::chrono::milliseconds{1000 * 1152 * 1000 / 44100});
  bytes vbri = frame();
  const bytes mark = of("VBRI");
  std::ranges::copy(mark, vbri.begin() + 36);
  vbri[52] = 0x07, vbri[53] = 0xd0;  // 2000 frames
  add(vbri, frames(2));
  const auto other = read(vbri);
  CHECK(other && other->length == std::chrono::milliseconds{2000LL * 1152 * 1000 / 44100});
}

void hostile_and_cut_files() {
  CHECK(!read({}));
  CHECK(!read(of("ID3")));
  CHECK(!read(of("not a song at all, only words")));
  CHECK(!read(bytes(100'000, 0xff)));
  // A tag that says it is longer than the file.
  bytes huge = of("ID3");
  add(huge, {4, 0, 0, 0x7f, 0x7f, 0x7f, 0x7f});
  add(huge, frames(2));
  CHECK(!read(huge));
  // A frame that says it is longer than its tag: the tag's texts end there.
  bytes lying = tag_frame("TIT2", encoded(0, of("x")), 3);
  lying[6] = 0x10;
  bytes file = tagged(3, lying);
  add(file, frames(2));
  const auto facts = read(file);
  CHECK(facts && text(facts->title).empty());
  // Every beginning of a good file is read without harm.
  bytes good = tagged(4, tag_frame("TIT2", encoded(1, {0xff, 0xfe, 'a', 0}), 4), 0x40);
  add(good, frames(2));
  for (std::size_t length = 0; length <= good.size(); ++length)
    (void)read(bytes(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(length)));
}

void a_title_from_the_name() {
  CHECK(text(board::title_from_name("Some song.mp3")) == "Some song");
  CHECK(text(board::title_from_name("A.MP3")) == "A");
}

}  // namespace

int main() {
  a_tag_of_each_encoding();
  a_long_text_is_cut_at_a_whole_character();
  unsynchronised_frames_of_2_4();
  the_old_tag_at_the_end();
  a_counted_length();
  hostile_and_cut_files();
  a_title_from_the_name();
  return failures == 0 ? 0 : 1;
}
