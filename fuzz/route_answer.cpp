// Fuzz target for the reader of a route in the watch's port (ports/esp32s3_amoled_175/watch/main/route_answer.cpp):
// the answer comes from a server.
//
// The reader is plain C++, so this target is built with Clang and libFuzzer (one command line):
//   clang++ -std=c++23 -g -O1 -fsanitize=fuzzer,address,undefined -Iinclude -Iexamples/watch
//       -Iports/esp32s3_amoled_175/watch/main fuzz/route_answer.cpp
//       ports/esp32s3_amoled_175/watch/main/route_answer.cpp examples/watch/route.cpp -o build/fuzz/route_answer
//   build/fuzz/route_answer fuzz/corpus/route_answer -max_total_time=60
//
// Beyond "no crash, no sanitizer report" it checks that a route that was read has points on the ground, turns on
// its line and streets that end, and that an answer that was refused leaves no route.

#include "route_answer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace {

void require(bool ok) {
  if (!ok) __builtin_trap();
}

bool is_on_the_ground(const watch::ground_place& p) {
  return p.latitude >= -90'000'000 && p.latitude <= 90'000'000 && p.longitude >= -180'000'000 &&
         p.longitude <= 180'000'000;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  static route_answer::workspace work;
  static watch::route route;
  const bool read = route_answer::read({reinterpret_cast<const char*>(data), size}, work, route);
  require(read == route.held());
  require(!read || !route.line().empty());
  require(std::ranges::all_of(route.line(), is_on_the_ground));
  require(std::ranges::all_of(route.turns(), [](const watch::route_turn& turn) {
    return turn.at < route.line().size() && std::ranges::contains(turn.street, '\0');
  }));
  return 0;
}
