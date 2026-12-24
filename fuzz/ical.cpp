// Fuzz target for the calendar reader of the watch's port (ports/esp32s3_amoled_175/watch/main/ical.cpp): a
// calendar comes from a server.
//
// The reader is plain C++, so this target is built with Clang and libFuzzer:
//   clang++ -std=c++23 -g -O1 -fsanitize=fuzzer,address,undefined -Iports/esp32s3_amoled_175/watch/main
//       fuzz/ical.cpp ports/esp32s3_amoled_175/watch/main/ical.cpp -o build/fuzz/ical   (one command line)
//   build/fuzz/ical fuzz/corpus/ical -max_total_time=60
//
// Beyond "no crash, no sanitizer report" it checks that each entry touches the days that were asked for, that
// they are in order, that the texts end inside their room, and that the file gives the same wherever it is cut.

#include "ical.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace {

void require(bool ok) {
  if (!ok) __builtin_trap();
}

constexpr ical::asked_days asked{.first = std::chrono::local_days{std::chrono::year{2026} / 12 / 9}, .count = 3,
                                 .ahead = std::chrono::hours{1}};
using room = std::array<ical::entry, 8>;

ical::result read(std::string_view file, room& into, std::size_t piece) {
  const auto reader = std::make_unique<ical::reader>(asked, into);
  for (std::size_t at = 0; at < file.size(); at += piece) reader->take(file.substr(at, piece));
  return reader->finish();
}

bool is_sound(const ical::entry& e) {
  return e.from < asked.first + std::chrono::days{asked.count} && e.to >= e.from && e.to >= asked.first &&
         e.title.back() == 0 && e.place.back() == 0;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const std::string_view file{reinterpret_cast<const char*>(data), size};
  static room whole, cut;
  const ical::result of_whole = read(file, whole, size + 1), of_cut = read(file, cut, 3);
  require(of_whole.entries <= whole.size() && of_whole.entries == of_cut.entries);
  require(of_whole.not_read == of_cut.not_read && of_whole.left_out == of_cut.left_out);
  const auto read_ones = std::span{whole}.first(of_whole.entries);
  require(std::ranges::all_of(read_ones, is_sound) && std::ranges::is_sorted(read_ones, {}, &ical::entry::from));
  return 0;
}
