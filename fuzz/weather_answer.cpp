// Fuzz target for the reader of the weather in the watch's port (ports/esp32s3_amoled_175/watch/main/forecast.cpp):
// the answer comes from a server.
//
// The reader is plain C++, so this target is built with Clang and libFuzzer (one command line):
//   clang++ -std=c++23 -g -O1 -fsanitize=fuzzer,address,undefined
//       -Iports/esp32s3_amoled_175/watch/main fuzz/weather_answer.cpp
//       ports/esp32s3_amoled_175/watch/main/forecast.cpp -o build/fuzz/weather_answer
//   build/fuzz/weather_answer fuzz/corpus/weather_answer -max_total_time=60
//
// Beyond "no crash, no sanitizer report" it checks that a weather that was read has degrees that the watch
// shows and a sky of the table, and that a zone that was read is less than a day from the universal time.

#include "forecast.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace {

void require(bool ok) {
  if (!ok) __builtin_trap();
}

bool is_shown(int degrees) { return degrees >= forecast::coldest && degrees <= forecast::hottest; }

bool is_sound(const forecast::weather& read) {
  return is_shown(read.now) && is_shown(read.highest) && is_shown(read.lowest) &&
         read.sky_code >= 0 && read.sky_code <= forecast::last_sky_code;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  // The answer stands in memory of its exact size, so that a read past its end is a report.
  const auto alone = std::make_unique<char[]>(size);
  std::copy_n(data, size, alone.get());
  const std::string_view answer{alone.get(), size};
  const auto read = forecast::read(answer);
  require(!read || is_sound(*read));
  const auto ahead = forecast::zone(answer);
  require(!ahead || std::chrono::abs(*ahead) < std::chrono::days{1});
  return 0;
}
