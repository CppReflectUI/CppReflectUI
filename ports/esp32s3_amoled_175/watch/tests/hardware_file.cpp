// The file of the card's check: what is written is what is accepted, and nothing else.
#include "hardware_file.hpp"

#include <array>
#include <cstdio>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (ok) return;
  ++failures;
  std::printf("FAIL %s\n", what);
}

}  // namespace

int main() {
  static std::array<std::uint8_t, hardware::check_bytes> block;
  hardware::fill(block);
  check(hardware::came_back(block), "the block as written comes back");

  block[hardware::check_bytes / 2] ^= 1;
  check(!hardware::came_back(block), "one changed bit is seen");
  hardware::fill(block);

  // Two halves read in the wrong order hold the right bytes at the wrong places.
  constexpr std::size_t half = hardware::check_bytes / 2;
  for (std::size_t i = 0; i < half; ++i) std::swap(block[i], block[i + half]);
  check(!hardware::came_back(block), "halves in the wrong order are seen");
  hardware::fill(block);

  check(!hardware::came_back(std::span{block}.first(half)), "a short file is seen");

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
