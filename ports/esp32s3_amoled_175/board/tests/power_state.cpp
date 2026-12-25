// A desk check of what the power chip's registers mean.
#include "power_state.hpp"

#include <cstdio>

namespace {

int failures = 0;
void check(bool ok, const char* what) {
  if (!ok) std::printf("power_state: %s\n", what), ++failures;
}

constexpr std::uint8_t on_usb = 1U << 5;  // of the first status: says nothing about a battery

void the_other_bits_stay() {
  using board::with_bits;
  check(with_bits(0b1110'0101, board::charge_current_bits, board::charge_at_300_ma) == 0b1110'1001,
        "a limit takes the place of the old one, and the other bits stay");
  check(with_bits(0, board::charge_voltage_bits, 0xFF) == board::charge_voltage_bits, "no value reaches the other bits");
  check(with_bits(0b0010'0000, board::restarts_the_power, board::restarts_the_power) == 0b0010'0010,
        "a restart of the power sets its bit and leaves the chip's other switches");
}

}  // namespace

int main() {
  using board::battery_in;
  const std::uint8_t there = board::battery_is_there | on_usb;
  check(!battery_in(on_usb, 1U << 5, 50), "no cell has no percentage, whatever the gauge says");
  const auto charges = battery_in(there, (1U << 5) | 0b11, 40);
  check(charges && charges->percent == 40 && charges->charging, "current goes into the cell");
  const auto drains = battery_in(there, 2U << 5, 82);
  check(drains && drains->percent == 82 && !drains->charging, "current comes out of the cell");
  const auto rests = battery_in(there, 0b100, 100);
  check(rests && rests->percent == 100 && !rests->charging, "a full cell rests");
  check(battery_in(there, 0, 0).has_value(), "an empty cell is a cell");
  check(!battery_in(there, 0, 101) && !battery_in(there, 0, 255), "more than full is no reading");
  the_other_bits_stay();
  return failures == 0 ? 0 : 1;
}
