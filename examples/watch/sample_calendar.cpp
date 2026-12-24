// The invented days of the pictures, the scenarios and the desk's window. A watch that reads a real calendar leaves this
// file out.

#include "calendar.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <string_view>

namespace watch {

void set_sample_calendar() {
  using namespace std::chrono_literals;
  static constexpr std::chrono::local_days thursday{std::chrono::year{2026} / 12 / 10};
  constexpr auto at = [](
                        int day,
                        std::chrono::minutes from,
                        std::chrono::minutes lasts,
                        std::string_view title,
                        std::string_view place = ""
                      ) {
    const auto starts = thursday + std::chrono::days{day} + from;
    appointment a{.from = starts, .to = starts + lasts};
    std::ranges::copy(title, a.title);
    std::ranges::copy(place, a.place);
    return a;
  };
  static constexpr std::array samples{
    at(-1, 6h + 45min, 30min, "RUN", "5 km"),
    at(-1, 9h + 30min, 15min, "STAND-UP", "room 1"),
    at(-1, 11h, 1h, "PLANNING", "room 3"),
    at(-1, 12h + 30min, 45min, "LUNCH", "with Sam"),
    at(-1, 14h, 1h, "REVIEW", "room 2"),
    at(-1, 16h, 30min, "CALL JO"),
    at(-1, 18h + 30min, 45min, "SHOPPING", "market"),
    at(-1, 20h, 1h, "DINNER", "at home"),
    at(0, 7h, 45min, "SWIM", "city pool"),
    at(0, 9h + 30min, 1h, "STAND-UP"),
    at(0, 12h, 45min, "LUNCH"),
    at(0, 13h + 30min, 1h, "DENTIST", "High Street"),
    at(0, 15h + 15min, 1h, "REVIEW", "room 2"),
    at(0, 16h + 30min, 20min, "CALL MIA"),
    at(0, 18h, 40min, "RUN", "5 km"),
    at(0, 20h, 1h, "DINNER", "at home"),
    at(1, 8h, 90min, "TRAIN", "platform 4"),
    at(1, 10h, 2h, "WORKSHOP", "hall A"),
    at(1, 13h, 45min, "LUNCH", "with Sam"),
    at(1, 15h, 1h, "DEMO", "hall B"),
    at(1, 17h + 40min, 90min, "TRAIN", "platform 1"),
    at(1, 19h + 30min, 2h, "CINEMA", "screen 3"),
    at(1, 21h + 45min, 20min, "TAXI", "home"),
    at(1, 22h + 30min, 30min, "PACK", "for Saturday"),
  };
  set_wall_time(thursday + 10h + 9min);
  set_calendar(calendar_is::read, samples);
}

}  // namespace watch
