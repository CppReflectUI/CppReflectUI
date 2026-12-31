#include "guidance.hpp"

#include <algorithm>
#include <utility>

namespace watch {
namespace {

constexpr int grows = 2;

}  // namespace

void guide::forget_the_way() {
  way_.drop();
  paused_          = false;
  follower_        = {};
  progress_        = {};
  failed_          = false;
  refused_         = false;
  outdated_        = asked_;
  waits_until_     = {};
  tries_again_in_  = first_try_again;
  asks_anew_after_ = first_asks_anew;
}

void guide::go(ground_place to, travel how) {
  forget_the_way();
  to_          = to;
  how_         = how;
  needs_a_way_ = true;
}

void guide::end() {
  forget_the_way();
  to_          = std::nullopt;
  needs_a_way_ = false;
}

void guide::go_on(moment now) {
  paused_    = false;
  off_since_ = std::nullopt;
  if (knows_the_place(now)) follow(now);
}

void guide::stands_at(ground_place at, moment now) {
  at_       = at;
  at_since_ = now;
  follow(now);
}

void guide::follow(moment now) {
  if (paused_ || !way_.held()) return;
  progress_ = follower_.follow(way_, *at_);
  if (progress_.where == wearer_is::off_the_route) return left_the_way(now);
  off_since_ = std::nullopt;
  // On the way again, or there: what was asked for while the wearer was off it is of no use.
  needs_a_way_     = false;
  outdated_        = asked_;
  asks_anew_after_ = first_asks_anew;
}

void guide::left_the_way(moment now) {
  if (!off_since_) off_since_ = now;
  if (needs_a_way_ || asked_ || now - *off_since_ < asks_anew_after_) return;
  needs_a_way_     = true;
  asks_anew_after_ = std::min(asks_anew_after_ * grows, last_asks_anew);
}

bool guide::knows_the_place(moment now) const { return at_ && now - at_since_ <= a_place_holds; }

std::optional<ground_place> guide::start_of_a_way(moment now) const {
  return knows_the_place(now) ? at_ : kept_;
}

std::optional<route_request> guide::take_request(moment now) {
  const std::optional<ground_place> from = start_of_a_way(now);
  if (paused_ || !needs_a_way_ || asked_ || !from || now < waits_until_) return std::nullopt;
  if (asked_at_ && now - *asked_at_ < between_requests) return std::nullopt;
  asked_    = true;
  asked_at_ = now;
  return route_request{.from = *from, .to = *to_, .how = how_};
}

void guide::answered(
  answer came, moment now, std::span<const ground_place> line, std::span<const route_turn> turns,
  std::chrono::seconds takes
) {
  asked_ = false;
  if (std::exchange(outdated_, false)) return;
  failed_ = came == answer::nothing;
  if (failed_) {
    waits_until_    = now + tries_again_in_;
    tries_again_in_ = std::min(tries_again_in_ * grows, last_try_again);
    return;
  }
  needs_a_way_    = false;
  tries_again_in_ = first_try_again;
  if (came == answer::a_route) take_the_way(line, turns, takes, now);
  refused_ = !way_.held();
}

void guide::take_the_way(
  std::span<const ground_place> line, std::span<const route_turn> turns, std::chrono::seconds takes,
  moment now
) {
  progress_  = {};
  follower_  = {};
  off_since_ = std::nullopt;
  if (way_.take(line, turns, takes) && knows_the_place(now)) follow(now);
}

guidance guide::status(moment now) const {
  if (!to_) return guidance::none;
  if (paused_) return guidance::paused;
  if (refused_) return guidance::no_way;
  if (progress_.where == wearer_is::there) return guidance::there;
  if (!knows_the_place(now)) return without_a_fix();
  return way_.held() ? along_the_way() : failed_ ? guidance::no_connection : guidance::asking;
}

guidance guide::without_a_fix() const {
  if (!kept_) return guidance::no_place;
  if (way_.held()) return guidance::from_the_last_place;
  return failed_ ? guidance::no_connection : guidance::asking;
}

guidance guide::along_the_way() const {
  return progress_.where == wearer_is::on_the_route ? guidance::on_the_way : guidance::off_the_way;
}

}  // namespace watch
