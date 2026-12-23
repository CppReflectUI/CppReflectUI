// ID3 tags and MPEG frame headers, as id3.org and ISO/IEC 11172-3 lay them out.

#include "mp3_file.hpp"

#include <algorithm>
#include <cstring>
#include <optional>

namespace board {
namespace {

constexpr std::size_t tag_header_bytes   = 10;  // of an ID3v2 tag, and of one of its frames
constexpr std::uint8_t oldest_tag        = 3;
constexpr std::uint8_t newest_tag        = 4;
constexpr std::uint8_t tag_unsynced      = 0x80;
constexpr std::uint8_t tag_extended      = 0x40;
constexpr std::uint8_t tag_has_footer    = 0x10;
// The second byte of a frame's flags, where the two versions put them.
constexpr std::uint8_t v3_compressed = 0x80, v3_encrypted = 0x40, v3_grouped = 0x20;
constexpr std::uint8_t v4_grouped = 0x40, v4_compressed = 0x08, v4_encrypted = 0x04, v4_unsynced = 0x02,
                       v4_with_length = 0x01;
constexpr int most_tag_frames         = 512;  // more than any tag holds: a bound for a hostile one
constexpr std::size_t text_frame_read = 512;  // enough for a text of song_text_bytes in any encoding

constexpr std::size_t id3v1_bytes      = 128;
constexpr std::size_t id3v1_title_at   = 3;
constexpr std::size_t id3v1_artist_at  = 33;
constexpr std::size_t id3v1_text_bytes = 30;

constexpr std::size_t frame_header_bytes = 4;
constexpr std::size_t search_bytes       = 2 * 1024;   // one read of the search for the first frame
constexpr std::uint64_t search_limit     = 32 * 1024;  // how far the first frame may lie after the tag
constexpr std::size_t header_read        = 64;         // a frame's header and what Xing or VBRI write after it

constexpr char32_t replacement_of_none = 0;
constexpr char32_t first_printed       = 0x20;
constexpr char32_t delete_character    = 0x7f;
constexpr char32_t first_high_surrogate = 0xd800, first_low_surrogate = 0xdc00, past_surrogates = 0xe000;
constexpr char32_t past_unicode = 0x110000;
constexpr char32_t byte_order_mark = 0xfeff, swapped_byte_order_mark = 0xfffe;

std::uint32_t big_endian(std::span<const std::uint8_t> bytes) {
  std::uint32_t out = 0;
  for (const std::uint8_t b : bytes) out = out << 8 | b;
  return out;
}

// A number of seven bits a byte; nothing when a byte has its high bit set.
std::optional<std::uint32_t> syncsafe(std::span<const std::uint8_t> bytes) {
  std::uint32_t out = 0;
  for (const std::uint8_t b : bytes) {
    if (b & 0x80) return std::nullopt;
    out = out << 7 | b;
  }
  return out;
}

bool starts_with(std::span<const std::uint8_t> bytes, std::string_view what) {
  return bytes.size() >= what.size() && std::memcmp(bytes.data(), what.data(), what.size()) == 0;
}

// Writes whole characters into a song_text, and leaves its closing zero.
class text_writer {
 public:
  explicit text_writer(song_text& to) : to_(to) { to_ = {}; }

  // False when the character does not fit: the text ends there.
  bool put(char32_t c) {
    if (c < first_printed || c == delete_character || c >= past_unicode) return true;
    if (c >= first_high_surrogate && c < past_surrogates) return true;
    std::array<char, 4> bytes{};
    const std::size_t count = encode(c, bytes);
    if (used_ + count >= to_.size()) return false;
    std::memcpy(to_.data() + used_, bytes.data(), count);
    used_ += count;
    return true;
  }

 private:
  static std::size_t encode(char32_t c, std::array<char, 4>& out) {
    if (c < 0x80) return out = {static_cast<char>(c)}, 1;
    const std::size_t count = c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    for (std::size_t i = count - 1; i > 0; --i, c >>= 6) out[i] = static_cast<char>(0x80 | (c & 0x3f));
    constexpr std::array<std::uint8_t, 5> lead{0, 0, 0xc0, 0xe0, 0xf0};
    out[0] = static_cast<char>(lead[count] | c);
    return count;
  }

  song_text& to_;
  std::size_t used_ = 0;
};

void from_latin1(std::span<const std::uint8_t> in, song_text& to) {
  text_writer out{to};
  for (const std::uint8_t b : in)
    if (b == 0 || !out.put(b)) return;
}

struct decoded {
  char32_t character;
  std::size_t bytes;  // how many of the input it took
};

// The character that begins `in`, which is not empty. A byte that begins none is passed over.
decoded one_of_utf8(std::span<const std::uint8_t> in) {
  const std::uint8_t lead = in[0];
  if (lead < 0x80) return {lead, 1};
  const std::size_t count = (lead & 0xe0) == 0xc0 ? 2 : (lead & 0xf0) == 0xe0 ? 3 : (lead & 0xf8) == 0xf0 ? 4 : 0;
  if (count == 0 || count > in.size()) return {replacement_of_none, 1};
  char32_t c = lead & (0x7f >> count);
  for (std::size_t i = 1; i < count; ++i) {
    if ((in[i] & 0xc0) != 0x80) return {replacement_of_none, i};
    c = c << 6 | (in[i] & 0x3f);
  }
  constexpr std::array<char32_t, 5> least{0, 0, 0x80, 0x800, 0x10000};  // a longer form is no character
  return {c < least[count] ? replacement_of_none : c, count};
}

void from_utf8(std::span<const std::uint8_t> in, song_text& to) {
  text_writer out{to};
  while (!in.empty() && in[0] != 0) {
    const decoded one = one_of_utf8(in);
    if (!out.put(one.character)) return;
    in = in.subspan(one.bytes);
  }
}

char32_t unit_at(std::span<const std::uint8_t> in, std::size_t at, bool big) {
  return static_cast<char32_t>(big ? in[at] << 8 | in[at + 1] : in[at + 1] << 8 | in[at]);
}

// The character that begins `in`, which holds two bytes at least.
decoded one_of_utf16(std::span<const std::uint8_t> in, bool big) {
  const char32_t first = unit_at(in, 0, big);
  if (first < first_high_surrogate || first >= first_low_surrogate || in.size() < 4) return {first, 2};
  const char32_t second = unit_at(in, 2, big);
  if (second < first_low_surrogate || second >= past_surrogates) return {replacement_of_none, 2};
  return {0x10000 + ((first - first_high_surrogate) << 10) + (second - first_low_surrogate), 4};
}

void from_utf16(std::span<const std::uint8_t> in, bool big, song_text& to) {
  text_writer out{to};
  while (in.size() >= 2) {
    const decoded one = one_of_utf16(in, big);
    if (one.character == 0 || (one.character != byte_order_mark && !out.put(one.character))) return;
    in = in.subspan(one.bytes);
  }
}

// The text of a text frame: its first byte names the encoding.
void text_of(std::span<const std::uint8_t> frame, song_text& to) {
  if (frame.empty()) return;
  const std::uint8_t encoding = frame[0];
  std::span<const std::uint8_t> in = frame.subspan(1);
  if (encoding == 0) return from_latin1(in, to);
  if (encoding == 3) return from_utf8(in, to);
  if (encoding == 2) return from_utf16(in, true, to);
  if (encoding != 1 || in.size() < 2) return;
  const char32_t mark = unit_at(in, 0, true);
  if (mark != byte_order_mark && mark != swapped_byte_order_mark) return;
  from_utf16(in.subspan(2), mark == byte_order_mark, to);
}

// Unsynchronisation put a zero after every 0xff: takes them out, and returns how much is left.
std::size_t resynced(std::span<std::uint8_t> bytes) {
  std::size_t kept = 0;
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    bytes[kept++] = bytes[i];
    if (bytes[i] == 0xff && i + 1 < bytes.size() && bytes[i + 1] == 0) ++i;
  }
  return kept;
}

struct tag {
  std::uint8_t version;
  std::uint8_t flags;
  std::uint64_t frames_from;
  std::uint64_t frames_to;
  std::uint64_t ends;  // where what follows the tag begins
};

std::optional<tag> tag_at_the_start(file_bytes& file) {
  std::array<std::uint8_t, tag_header_bytes> head{};
  if (file.read(0, head) != head.size() || !starts_with(head, "ID3")) return std::nullopt;
  const auto size = syncsafe(std::span{head}.subspan(6, 4));
  if (!size) return std::nullopt;
  const std::uint8_t flags     = head[5];
  const std::uint64_t to       = tag_header_bytes + *size;
  const std::uint64_t footer   = (flags & tag_has_footer) ? tag_header_bytes : 0;
  return tag{.version = head[3], .flags = flags, .frames_from = tag_header_bytes, .frames_to = to,
             .ends = to + footer};
}

// Where the first frame lies: past an extended header when the tag has one.
std::uint64_t first_tag_frame(file_bytes& file, const tag& t) {
  if (!(t.flags & tag_extended)) return t.frames_from;
  std::array<std::uint8_t, 4> raw{};
  if (file.read(t.frames_from, raw) != raw.size()) return t.frames_to;
  if (t.version == oldest_tag) return t.frames_from + raw.size() + big_endian(raw);
  return t.frames_from + syncsafe(raw).value_or(t.frames_to);
}

struct tag_frame {
  std::array<char, 4> id;
  std::uint64_t data_from;
  std::uint32_t size;
  std::uint8_t format;  // the second byte of its flags
};

// The frame at `at`, or nothing where the frames end: padding, a size that does not fit, the tag's end.
std::optional<tag_frame> tag_frame_at(file_bytes& file, const tag& t, std::uint64_t at) {
  std::array<std::uint8_t, tag_header_bytes> head{};
  if (at + head.size() > t.frames_to || file.read(at, head) != head.size() || head[0] == 0) return std::nullopt;
  const auto raw  = std::span{head}.subspan(4, 4);
  const auto size = t.version == newest_tag ? syncsafe(raw) : std::optional{big_endian(raw)};
  if (!size || *size > t.frames_to - at - head.size()) return std::nullopt;
  tag_frame out{.id = {}, .data_from = at + head.size(), .size = *size, .format = head[9]};
  std::memcpy(out.id.data(), head.data(), out.id.size());
  return out;
}

bool is_readable(const tag& t, const tag_frame& f) {
  const std::uint8_t closed = t.version == newest_tag ? v4_compressed | v4_encrypted : v3_compressed | v3_encrypted;
  return !(f.format & closed);
}

// The bytes before the text: a group's number, and in 2.4 the length before unsynchronisation.
std::size_t before_the_text(const tag& t, const tag_frame& f) {
  if (t.version != newest_tag) return (f.format & v3_grouped) ? 1 : 0;
  return ((f.format & v4_grouped) ? 1 : 0) + ((f.format & v4_with_length) ? 4 : 0);
}

bool is_unsynced(const tag& t, const tag_frame& f) {
  return t.version == newest_tag && ((t.flags & tag_unsynced) || (f.format & v4_unsynced));
}

void read_text_frame(file_bytes& file, const tag& t, const tag_frame& f, song_text& to) {
  if (!is_readable(t, f)) return;
  std::array<std::uint8_t, text_frame_read> raw{};
  const std::size_t got = file.read(f.data_from, std::span{raw}.first(std::min<std::size_t>(f.size, raw.size())));
  std::span<std::uint8_t> data = std::span{raw}.first(got);
  data = data.subspan(std::min(before_the_text(t, f), data.size()));
  if (is_unsynced(t, f)) data = data.first(resynced(data));
  text_of(data, to);
}

// Whether the tag's frames can be walked. In 2.3 unsynchronisation changes the sizes, which is not undone.
bool is_walkable(const tag& t) {
  if (t.version < oldest_tag || t.version > newest_tag) return false;
  return !(t.version == oldest_tag && (t.flags & tag_unsynced));
}

void read_tag(file_bytes& file, const tag& t, mp3_facts& facts) {
  if (!is_walkable(t)) return;
  std::uint64_t at = first_tag_frame(file, t);
  for (int i = 0; i < most_tag_frames; ++i) {
    const auto f = tag_frame_at(file, t, at);
    if (!f) return;
    const std::string_view id{f->id.data(), f->id.size()};
    if (id == "TIT2") read_text_frame(file, t, *f, facts.title);
    if (id == "TPE1") read_text_frame(file, t, *f, facts.artist);
    at = f->data_from + f->size;
  }
}

// A text of an ID3v1 tag: Latin-1, padded with zeros or spaces.
void id3v1_text(std::span<const std::uint8_t> field, song_text& to) {
  if (to[0] != 0) return;  // the newer tag said it
  std::size_t length = field.size();
  while (length > 0 && (field[length - 1] == ' ' || field[length - 1] == 0)) --length;
  from_latin1(field.first(length), to);
}

// The ID3v1 tag at the end of the file: its texts where the newer tag had none. Returns where sound ends.
std::uint64_t read_id3v1(file_bytes& file, std::uint64_t size, mp3_facts& facts) {
  std::array<std::uint8_t, id3v1_bytes> raw{};
  if (size < raw.size() || file.read(size - raw.size(), raw) != raw.size() || !starts_with(raw, "TAG")) return size;
  const std::span<const std::uint8_t> all{raw};
  id3v1_text(all.subspan(id3v1_title_at, id3v1_text_bytes), facts.title);
  id3v1_text(all.subspan(id3v1_artist_at, id3v1_text_bytes), facts.artist);
  return size - raw.size();
}

struct mpeg_frame {
  bool newest;  // MPEG 1: else MPEG 2 or 2.5
  bool mono;
  std::uint32_t rate;     // samples a second
  std::uint32_t kbit;     // thousands of bits a second
  std::uint32_t samples;  // of one channel in one frame
  std::uint32_t bytes;    // of the whole frame
};

// The header of an MPEG Layer III frame, if `h` begins with one.
std::optional<mpeg_frame> mpeg_frame_of(std::span<const std::uint8_t> h) {
  constexpr std::array<std::uint32_t, 15> newest_kbit{0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320};
  constexpr std::array<std::uint32_t, 15> older_kbit{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160};
  constexpr std::array<std::uint32_t, 3> newest_rates{44'100, 48'000, 32'000};
  constexpr unsigned layer_three = 1, no_version = 1, newest_version = 3, second_version = 2, one_channel = 3;
  if (h.size() < frame_header_bytes || h[0] != 0xff || (h[1] & 0xe0) != 0xe0) return std::nullopt;
  const unsigned version = h[1] >> 3 & 3, layer = h[1] >> 1 & 3, kbit_at = h[2] >> 4, rate_at = h[2] >> 2 & 3;
  if (version == no_version || layer != layer_three || kbit_at == 0 || kbit_at == 15 || rate_at == 3)
    return std::nullopt;
  const bool newest         = version == newest_version;
  const std::uint32_t rate  = newest_rates[rate_at] >> (newest ? 0 : version == second_version ? 1 : 2);
  const std::uint32_t kbit  = newest ? newest_kbit[kbit_at] : older_kbit[kbit_at];
  const std::uint32_t samples = newest ? 1152 : 576;
  const std::uint32_t padding = h[2] >> 1 & 1;
  return mpeg_frame{.newest = newest, .mono = (h[3] >> 6) == one_channel, .rate = rate, .kbit = kbit,
                    .samples = samples, .bytes = samples / 8 * kbit * 1000 / rate + padding};
}

struct found_frame {
  std::uint64_t at;
  mpeg_frame frame;
};

// Whether a frame of the same kind follows, or the sound ends here: a header alone may be chance.
bool is_followed(file_bytes& file, const found_frame& one, std::uint64_t to) {
  const std::uint64_t next = one.at + one.frame.bytes;
  if (next + frame_header_bytes > to) return next <= to;
  std::array<std::uint8_t, frame_header_bytes> raw{};
  if (file.read(next, raw) != raw.size()) return false;
  const auto after = mpeg_frame_of(raw);
  return after && after->rate == one.frame.rate && after->newest == one.frame.newest;
}

std::optional<found_frame> frame_in(file_bytes& file, std::span<const std::uint8_t> piece, std::uint64_t from,
                                    std::uint64_t to) {
  for (std::size_t i = 0; i + frame_header_bytes <= piece.size(); ++i) {
    const auto frame = mpeg_frame_of(piece.subspan(i));
    if (!frame) continue;
    const found_frame one{.at = from + i, .frame = *frame};
    if (is_followed(file, one, to)) return one;
  }
  return std::nullopt;
}

std::optional<found_frame> first_frame(file_bytes& file, std::uint64_t from, std::uint64_t to) {
  std::array<std::uint8_t, search_bytes> piece{};
  const std::uint64_t limit = std::min(to, from + search_limit);
  // The pieces overlap by a header less one byte, so none is missed between two.
  for (std::uint64_t at = from; at < limit; at += piece.size() - frame_header_bytes + 1) {
    const std::size_t got = file.read(at, piece);
    if (const auto found = frame_in(file, std::span{piece}.first(got), at, to)) return found;
    if (got < piece.size()) break;
  }
  return std::nullopt;
}

// The count of frames a Xing or Info header gives, or a VBRI header, in the first frame.
std::optional<std::uint32_t> counted_frames(file_bytes& file, const found_frame& first) {
  constexpr std::size_t vbri_at = 36, vbri_count_at = vbri_at + 14;
  constexpr std::uint32_t has_count = 1;
  std::array<std::uint8_t, header_read> raw{};
  const std::size_t got = file.read(first.at, raw);
  if (got < raw.size()) return std::nullopt;
  const std::span<const std::uint8_t> all{raw};
  const std::size_t side  = first.frame.newest ? (first.frame.mono ? 17 : 32) : (first.frame.mono ? 9 : 17);
  const auto xing         = all.subspan(frame_header_bytes + side);
  if ((starts_with(xing, "Xing") || starts_with(xing, "Info")) && (big_endian(xing.subspan(4, 4)) & has_count))
    return big_endian(xing.subspan(8, 4));
  if (starts_with(all.subspan(vbri_at), "VBRI")) return big_endian(all.subspan(vbri_count_at, 4));
  return std::nullopt;
}

std::chrono::milliseconds length_of(file_bytes& file, const found_frame& first, std::uint64_t sound_to) {
  if (const auto frames = counted_frames(file, first))
    return std::chrono::milliseconds{std::uint64_t{*frames} * first.frame.samples * 1000 / first.frame.rate};
  // Without a count, the bit rate of the first frame: bytes times 8 over kbit/s is milliseconds.
  return std::chrono::milliseconds{(sound_to - first.at) * 8 / first.frame.kbit};
}

}  // namespace

std::expected<mp3_facts, mp3_fault> read_mp3(file_bytes& file, std::uint64_t size) {
  mp3_facts facts{};
  std::uint64_t from = 0;
  if (const auto t = tag_at_the_start(file)) {
    read_tag(file, *t, facts);
    from = t->ends;
  }
  const std::uint64_t to = read_id3v1(file, size, facts);
  const auto first       = from < to ? first_frame(file, from, to) : std::nullopt;
  if (!first) return std::unexpected{mp3_fault::no_frame};
  facts.sound_from = first->at;
  facts.sound_to   = to;
  facts.length     = length_of(file, *first, to);
  return facts;
}

song_text title_from_name(std::string_view name) {
  constexpr std::size_t ending = std::string_view{".mp3"}.size();
  if (name.size() > ending && name[name.size() - ending] == '.') name.remove_suffix(ending);
  song_text out{};
  from_utf8({reinterpret_cast<const std::uint8_t*>(name.data()), name.size()}, out);
  return out;
}

}  // namespace board
