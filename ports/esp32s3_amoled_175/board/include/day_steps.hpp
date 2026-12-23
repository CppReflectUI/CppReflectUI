// The steps of a day, from a chip that only counts on. Nothing here knows the board, so a desk checks it.

#pragma once

#include <chrono>
#include <cstdint>
#include <optional>

namespace board {

// What the flash keeps between two starts.
struct kept_steps {
  std::int32_t day;         // counted from 1970, in local time; no_day when it was not known
  std::uint32_t walked;     // on that day
  std::uint32_t chip_said;  // the chip's own count then: it counts on while the board restarts
};
inline constexpr std::int32_t no_day = -1;

class day_steps {
 public:
  day_steps() = default;
  explicit day_steps(const kept_steps& kept) : kept_(kept) {}

  // The chip starts from zero again: it lost its power, or was set up anew.
  void chip_starts_anew() { kept_.chip_said = 0; }

  // What the chip says now, and the local time when it is known. A new day starts at zero with the steps since
  // the last call. Steps of a time with no known day belong to the day that is told next.
  void counted(std::uint32_t chip_says, std::optional<std::chrono::seconds> local) {
    const std::uint32_t more = chip_says >= kept_.chip_said ? chip_says - kept_.chip_said : chip_says;
    kept_.chip_said          = chip_says;
    dayless_ += more;
    if (!local) return;
    const auto today = static_cast<std::int32_t>(std::chrono::floor<std::chrono::days>(*local).count());
    if (today > kept_.day) kept_.walked = 0;  // a clock that is set back does not take steps away
    kept_.day = today;
    kept_.walked += dayless_;
    dayless_  = 0;
    day_known_ = true;
  }

  // The steps of today. While no day is known, the ones since the start.
  std::uint32_t today() const { return day_known_ ? kept_.walked : dayless_; }

  // What to keep, once a day is known: before that the flash holds the better answer.
  std::optional<kept_steps> to_keep() const { return day_known_ ? std::optional{kept_} : std::nullopt; }

 private:
  kept_steps kept_{.day = no_day, .walked = 0, .chip_said = 0};
  std::uint32_t dayless_ = 0;  // walked since the start, on a day not known yet
  bool day_known_        = false;
};

}  // namespace board
