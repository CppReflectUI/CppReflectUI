// editor-check: skip, it tests parts of crui/png.hpp that the editor stubs do not declare
// How crui/png.hpp makes the bytes of a picture from a pixel of a frame.
#include <crui/crui.hpp>
#include <crui/png.hpp>

#include "check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace {

// The parts of a pixel as bytes of a picture: the largest value of a channel stays the largest.
void widens_a_pixel() {
  constexpr unsigned five = 5, six = 6, most_of_five = 31, most_of_six = 63, most = 255;
  check(crui::detail::eight_bits(0, five) == 0 && crui::detail::eight_bits(most_of_five, five) == most);
  check(crui::detail::eight_bits(most_of_six, six) == most);
  constexpr unsigned half_of_five = 16, half_as_eight = 132;
  check(crui::detail::eight_bits(half_of_five, five) == half_as_eight);
  const std::array<std::byte, 2> red{std::byte{0x00}, std::byte{0xF8}};  // RGB565, low byte first
  const std::array<std::byte, 2> green{std::byte{0xE0}, std::byte{0x07}};
  const std::array<std::byte, 2> blue{std::byte{0x1F}, std::byte{0x00}};
  std::array<std::uint8_t, 3> out{};
  crui::detail::from_rgb565(red.data(), out.data());
  check(out[0] == 0 && out[1] == 0 && out[2] == most);
  crui::detail::from_rgb565(green.data(), out.data());
  check(out[0] == 0 && out[1] == most && out[2] == 0);
  crui::detail::from_rgb565(blue.data(), out.data());
  check(out[0] == most && out[1] == 0 && out[2] == 0);
  const std::array<std::byte, 3> plain{std::byte{1}, std::byte{2}, std::byte{3}};
  crui::detail::from_bytes(plain.data(), out.data());
  check(out[0] == 1 && out[1] == 2 && out[2] == 3);
}

}  // namespace

int main() {
  widens_a_pixel();
  return failures;
}
