#include "local_clock.hpp"

#include <utility>

namespace board {
namespace {

using namespace std::chrono_literals;

// The zones in use lie from twelve hours behind to fourteen hours ahead, in steps of a quarter of an hour.
constexpr local_clock::seconds farthest_behind = -12h;
constexpr local_clock::seconds farthest_ahead  = 14h;
using quarter_hours = std::chrono::duration<int, std::ratio<15 * 60>>;

}  // namespace

void local_clock::told_universal(seconds universal, seconds running) {
  universal_at_start_ = universal - running;
  learn_the_zone();
}

void local_clock::told_local(seconds local, seconds running) {
  phone_at_start_ = local - running;
  learn_the_zone();
}

void local_clock::told_zone(seconds ahead) {
  if (ahead >= farthest_behind && ahead <= farthest_ahead) zone_ = ahead;
}

// The phone's time is used once: a zone that is told later is newer than what an old time of the phone says.
void local_clock::learn_the_zone() {
  if (!universal_at_start_ || !phone_at_start_) return;
  const seconds ahead = *std::exchange(phone_at_start_, std::nullopt) - *universal_at_start_;
  told_zone(std::chrono::round<quarter_hours>(ahead));
}

std::optional<local_clock::seconds> local_clock::local(seconds running) const {
  if (universal_at_start_ && zone_) return *universal_at_start_ + *zone_ + running;
  if (phone_at_start_) return *phone_at_start_ + running;
  return std::nullopt;
}

}  // namespace board
