// The local time of day, put together from what each source knows. Nothing here knows the board, so a desk
// checks it.

#pragma once

#include <chrono>
#include <optional>

namespace board {

// A time server knows the universal time and no zone, a phone the local time and no zone, and a weather
// service only how far the zone of a place is from the universal time. Every time is in seconds since 1970;
// `running` is how long the board has run, which no source changes.
class local_clock {
 public:
  using seconds = std::chrono::seconds;

  // The universal time, from a time server.
  void told_universal(seconds universal, seconds running);
  // The local time, from a phone. With the universal time it also tells the zone.
  void told_local(seconds local, seconds running);
  // How far the local time is ahead of the universal one. What no zone on earth has is ignored.
  void told_zone(seconds ahead);

  // The local time, once the sources told enough for it.
  std::optional<seconds> local(seconds running) const;
  std::optional<seconds> zone() const { return zone_; }
  bool knows_universal() const { return universal_at_start_.has_value(); }

 private:
  void learn_the_zone();

  std::optional<seconds> universal_at_start_;
  std::optional<seconds> phone_at_start_;  // the phone's time, until it has told the zone
  std::optional<seconds> zone_;
};

}  // namespace board
