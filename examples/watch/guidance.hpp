#pragma once

// The guidance to a place: when the watch asks for a route, what it does with the answer, and what the
// wearer sees meanwhile. It knows no screen, no board and no service: a platform tells it the places and
// the answers with the time they came, and fulfils the requests.

#include "route.hpp"

#include <chrono>
#include <optional>
#include <span>
#include <utility>

namespace watch {

//! [guidance]
enum class travel { on_foot, by_bike };

enum class guidance {
  none,      // the wearer goes nowhere
  paused,    // the route is kept, and nothing is asked for
  no_place,  // the watch does not know, or no longer knows, where it is, and kept no place either
  from_the_last_place,  // a route from the place that was kept; the receiver has no place to follow it with
  asking,
  no_connection,  // it asks again by itself
  no_way,         // the service knows none, or none that the watch can hold
  on_the_way,
  off_the_way,  // it asks for another route by itself when this lasts
  there
};

struct route_request {
  ground_place from{};
  ground_place to{};
  travel how = travel::on_foot;
};

// What came of a request.
enum class answer { a_route, no_route, nothing };

class guide {
 public:
  using moment = std::chrono::steady_clock::time_point;

  guide()                        = default;
  guide(const guide&)            = delete;  // the progress points into the route
  guide& operator=(const guide&) = delete;

  // Guides the wearer to a place from now on, in the place of what was before.
  void go(ground_place to, travel how);
  void end();
  // While it is paused the watch asks for nothing and follows no place. Then it goes on from where the wearer
  // stands; `go` and `end` end the pause too.
  void pause() { paused_ = true; }
  void go_on(moment now);

  // The wearer stands here now: a place the receiver heard, never one that was kept.
  void stands_at(ground_place at, moment now);
  // The place the watch kept of an earlier fix, or none. While the receiver knows no place a route is asked
  // from it, so that a wearer indoors sees the way; it is followed once `stands_at` tells a place.
  // True when it is another than before.
  bool was_at(std::optional<ground_place> kept) { return !(std::exchange(kept_, kept) == kept); }

  // The request to send now, if any. The next one comes only after `answered`, and never within
  // `between_requests` of this one.
  std::optional<route_request> take_request(moment now);
  // Every request that was taken gets one answer. The line and the turns are of `a_route`.
  void answered(
    answer came, moment now, std::span<const ground_place> line = {},
    std::span<const route_turn> turns = {}, std::chrono::seconds takes = {}
  );

  guidance status(moment now) const;
  const route_progress& progress() const { return progress_; }
  // The route the wearer follows; none is held before the first answer.
  const route& way() const { return way_; }

 private:
  guidance along_the_way() const;
  guidance without_a_fix() const;
  bool knows_the_place(moment now) const;
  std::optional<ground_place> start_of_a_way(moment now) const;
  void forget_the_way();
  void follow(moment now);
  void left_the_way(moment now);
  void take_the_way(
    std::span<const ground_place> line, std::span<const route_turn> turns,
    std::chrono::seconds takes, moment now
  );

  std::optional<ground_place> to_{};
  travel how_ = travel::on_foot;
  std::optional<ground_place> at_{};
  moment at_since_{};
  std::optional<ground_place> kept_{};

  bool paused_      = false;
  bool needs_a_way_ = false;
  bool asked_       = false;  // a request waits for its answer
  bool outdated_    = false;  // that answer is for what the wearer no longer wants
  bool failed_      = false;  // the last answer was none
  bool refused_     = false;
  std::optional<moment> asked_at_{};
  moment waits_until_{};  // after an answer that was none
  std::chrono::seconds tries_again_in_{};
  std::chrono::seconds asks_anew_after_{};
  std::optional<moment> off_since_{};

  route way_{};
  route_follower follower_{};
  route_progress progress_{};
};
//! [guidance]

inline constexpr std::chrono::seconds between_requests{2};  // the service allows one a second
inline constexpr std::chrono::seconds first_try_again{5};
inline constexpr std::chrono::seconds last_try_again{60};
// Off the way for this long, the watch asks for another route, and waits twice as long each further time,
// so that a wearer who walks where no way is does not ask for ever.
inline constexpr std::chrono::seconds first_asks_anew{15};
inline constexpr std::chrono::seconds last_asks_anew{480};
inline constexpr std::chrono::seconds a_place_holds{30};

}  // namespace watch
