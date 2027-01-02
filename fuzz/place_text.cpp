// Fuzz target for the reader of the satellite receiver's text in the watch's port
// (ports/esp32s3_amoled_175/board/place_text.cpp): the lines come from a chip, over a bus.
//
// The reader is plain C++, so this target is built with Clang and libFuzzer (one command line):
//   clang++ -std=c++23 -g -O1 -fsanitize=fuzzer,address,undefined
//       -Iports/esp32s3_amoled_175/board/include fuzz/place_text.cpp
//       ports/esp32s3_amoled_175/board/place_text.cpp -o build/fuzz/place_text
//   build/fuzz/place_text fuzz/corpus/place_text -max_total_time=60
//
// The input is cut into lines as the board cuts the receiver's text: at each end of a line, and after the 99
// characters its line holds. Beyond "no crash, no sanitizer report" it checks that a place that was read lies on
// the earth and that every count is one that a sentence holds.

#include "place.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace {

using namespace std::string_view_literals;

constexpr std::size_t longest_line = 99;  // the board's line is 100 bytes with its end

void require(bool ok) {
  if (!ok) __builtin_trap();
}

bool is_on_the_earth(const board::place& at) {
  return at.latitude >= -board::most_north && at.latitude <= board::most_north &&
         at.longitude >= -board::most_east && at.longitude <= board::most_east;
}

bool is_a_count(int number) { return number >= 0 && number <= board::most_counted; }

bool is_sound(const board::listed& told) {
  return is_a_count(told.expected) && told.heard >= 0 &&
         told.heard <= board::satellites_a_sentence && is_a_count(told.strongest);
}

// Gives the reader one line, with its end, in memory of its exact size: a read past it is a report.
void give(std::string_view line) {
  const auto alone = std::make_unique<char[]>(line.size() + 1);  // all zeros, so the end is there
  std::copy(line.begin(), line.end(), alone.get());
  require(is_sound(board::listed_in(alone.get())));
  board::read_sentence(alone.get());
  const auto here = board::where();
  require(!here || is_on_the_earth(*here));
  require(is_a_count(board::satellites()) && board::heard() >= 0);
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  std::string_view rest{reinterpret_cast<const char*>(data), size};
  while (!rest.empty()) {
    const std::size_t end = rest.find_first_of("\n\r"sv);
    if (const std::string_view line = rest.substr(0, end); !line.empty())
      give(line.substr(0, longest_line));
    rest = end == rest.npos ? std::string_view{} : rest.substr(end + 1);
  }
  return 0;
}
