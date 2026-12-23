// A desk check of the steps of a day.
#include "day_steps.hpp"

#include <cstdio>

namespace {

int failures = 0;
void check(bool ok, const char* what) {
  if (!ok) std::printf("day_steps: %s\n", what), ++failures;
}

using namespace std::chrono_literals;
constexpr auto noon     = std::chrono::seconds{std::chrono::days{20'000}} + 12h;
constexpr auto at_night = std::chrono::seconds{std::chrono::days{20'000}} + 23h + 59min;

void a_day_is_counted_and_the_next_starts_at_zero() {
  board::day_steps steps;
  steps.counted(100, noon);
  steps.counted(150, at_night);
  check(steps.today() == 150, "a day adds up");
  steps.counted(153, at_night + 2min);
  check(steps.today() == 3, "a new day starts at zero with the steps since the last look");
}

void steps_before_the_day_is_known_are_not_lost() {
  board::day_steps steps{{.day = 20'000, .walked = 500, .chip_said = 700}};
  steps.counted(710, std::nullopt);
  check(steps.today() == 10, "with no day only the steps since the start are known");
  check(!steps.to_keep(), "and the flash is left as it is");
  steps.counted(711, noon);
  check(steps.today() == 511, "the day of the flash goes on");
  check(steps.to_keep()->walked == 511 && steps.to_keep()->chip_said == 711, "and is kept again");
}

void a_restart_loses_no_steps_and_adds_none_twice() {
  const board::kept_steps kept{.day = 20'000, .walked = 500, .chip_said = 700};
  board::day_steps went_on{kept};
  went_on.counted(730, noon);
  check(went_on.today() == 530, "the chip counted on while the board was away");
  board::day_steps anew{kept};
  anew.chip_starts_anew();
  anew.counted(730, noon);
  check(anew.today() == 1230, "a chip that starts anew has walked all it says");
  board::day_steps next_day{kept};
  next_day.counted(730, noon + 24h);
  check(next_day.today() == 30, "yesterday's steps stay in yesterday");
}

void odd_clocks_and_chips() {
  board::day_steps steps{{.day = 20'000, .walked = 500, .chip_said = 700}};
  steps.counted(20, noon);
  check(steps.today() == 520, "a chip that fell back has started anew");
  steps.counted(21, noon - 24h);
  check(steps.today() == 521, "a clock that is set back takes no steps away");
}

}  // namespace

int main() {
  a_day_is_counted_and_the_next_starts_at_zero();
  steps_before_the_day_is_known_are_not_lost();
  a_restart_loses_no_steps_and_adds_none_twice();
  odd_clocks_and_chips();
  return failures == 0 ? 0 : 1;
}
