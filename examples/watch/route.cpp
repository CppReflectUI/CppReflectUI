#include "route.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace watch {
namespace {

constexpr float metres_a_millionth = 0.111195F;  // of a degree of latitude, on a sphere of 6371 km
constexpr std::int64_t half_the_world = 180'000'000;
constexpr float a_millionth_in_radians =
  std::numbers::pi_v<float> / static_cast<float>(half_the_world);

// A place is that far from the route before it counts as left, for so many places in a row; and that near
// before the route counts as found. Between the two nothing changes, so the error of a receiver among
// houses does not flicker.
constexpr float left_when_aside  = 40;
constexpr float found_when_aside = 25;
constexpr int places_until_left  = 3;
constexpr float there_within     = 20;

// A place on the route is looked for a little behind the furthest one reached and some way ahead. Of two
// parts of the route that lie side by side the one closer along the way is meant, unless the other is nearer
// by more than its share of the way to it.
constexpr float looks_back  = 30;
constexpr float looks_ahead = 300;
constexpr float ahead_costs = 0.1F;
// When the route is looked for on its whole length, what is far along the way costs this much and no more:
// near the end of a round its first street is not taken, and a route joined much later is still found.
constexpr float far_costs      = 0.01F;
constexpr float far_costs_most = 10;

struct offset {
  float east;
  float north;
};

// From one place to another, on the flat: a route's parts are short enough. The difference is taken in whole
// millionths, because a float holds a longitude to a metre or worse.
offset between(ground_place from, ground_place to) {
  std::int64_t east = std::int64_t{to.longitude} - from.longitude;
  if (east > half_the_world) east -= 2 * half_the_world;
  if (east < -half_the_world) east += 2 * half_the_world;
  const std::int64_t north = std::int64_t{to.latitude} - from.latitude;
  const float shrinks      = std::cos(static_cast<float>(from.latitude) * a_millionth_in_radians);
  return {
    .east  = static_cast<float>(east) * metres_a_millionth * shrinks,
    .north = static_cast<float>(north) * metres_a_millionth
  };
}

struct nearest {
  float aside = std::numeric_limits<float>::infinity();
  float along = 0;
  float cost  = std::numeric_limits<float>::infinity();
};

struct stretch {
  float from;
  float to;
  float costs;  // of each metre from the furthest place reached
  float costs_most;
};

// The point of one part of the line that is nearest to the wearer and within the stretch.
nearest on_part(const route& on, std::size_t part, ground_place at, stretch where, float done) {
  const float starts = on.along(part);
  const float length = on.along(part + 1) - starts;
  const offset here  = between(at, on.line()[part]);
  const offset way   = between(on.line()[part], on.line()[part + 1]);
  const float square = way.east * way.east + way.north * way.north;
  const float share  = square > 0 ? -(here.east * way.east + here.north * way.north) / square : 0;
  const float low    = length > 0 ? std::clamp((where.from - starts) / length, 0.0F, 1.0F) : 0;
  const float high   = length > 0 ? std::clamp((where.to - starts) / length, 0.0F, 1.0F) : 0;
  const float t      = std::clamp(share, low, high);
  const float aside  = std::hypot(here.east + t * way.east, here.north + t * way.north);
  const float along  = starts + t * length;
  return {
    .aside = aside,
    .along = along,
    .cost  = aside + std::min(where.costs * std::abs(along - done), where.costs_most)
  };
}

nearest on_stretch(const route& on, ground_place at, stretch where, float done) {
  nearest best;
  for (std::size_t part = 0; part + 1 < on.line().size(); ++part) {
    if (on.along(part + 1) < where.from) continue;
    if (on.along(part) > where.to) break;
    const nearest here = on_part(on, part, at, where, done);
    if (here.cost < best.cost) best = here;
  }
  return best;
}

metres whole(float count) { return {static_cast<int>(std::lround(count))}; }

bool turns_follow(std::span<const route_turn> turns, std::size_t points) {
  const bool on_the_line =
    std::ranges::all_of(turns, [&](const route_turn& t) { return t.at < points; });
  return on_the_line && std::ranges::is_sorted(turns, {}, &route_turn::at);
}

}  // namespace

bool route::take(
  std::span<const ground_place> line, std::span<const route_turn> turns, std::chrono::seconds takes
) {
  drop();
  if (line.size() < 2 || line.size() > line_.size() || turns.size() > turns_.size()) return false;
  if (!turns_follow(turns, line.size())) return false;
  std::ranges::copy(line, line_.begin());
  std::ranges::copy(turns, turns_.begin());
  along_[0] = 0;
  for (std::size_t i = 1; i < line.size(); ++i) {
    const offset way = between(line[i - 1], line[i]);
    along_[i]        = along_[i - 1] + std::hypot(way.east, way.north);
  }
  points_     = line.size();
  turns_held_ = turns.size();
  takes_      = takes;
  return true;
}

void route::drop() {
  points_     = 0;
  turns_held_ = 0;
  takes_      = {};
}

route_progress route_follower::follow(const route& on, ground_place at) {
  if (!on.held()) return {};
  const bool lost = where_ == wearer_is::off_the_route;
  return say(on, lost ? look_for(on, at) : keep_up(on, at));
}

// Looks for the wearer on the whole route, and says how far aside the wearer is.
float route_follower::look_for(const route& on, ground_place at) {
  const nearest found = on_stretch(on, at, {0, on.length(), far_costs, far_costs_most}, done_);
  if (found.aside > found_when_aside) return found.aside;
  where_        = wearer_is::on_the_route;
  done_         = found.along;
  far_in_a_row_ = 0;
  return found.aside;
}

float route_follower::keep_up(const route& on, ground_place at) {
  const nearest here = on_stretch(
    on, at, {done_ - looks_back, done_ + looks_ahead, ahead_costs, ahead_costs * looks_ahead}, done_
  );
  far_in_a_row_ = here.aside > left_when_aside ? far_in_a_row_ + 1 : 0;
  if (far_in_a_row_ == 0) done_ = std::max(done_, here.along);
  if (where_ == wearer_is::there) return here.aside;
  if (on.length() - done_ <= there_within) where_ = wearer_is::there;
  if (far_in_a_row_ >= places_until_left) where_ = wearer_is::off_the_route;
  return here.aside;
}

route_progress route_follower::say(const route& on, float aside) const {
  const float left  = on.length() - done_;
  const float share = on.length() > 0 ? left / on.length() : 0;
  route_progress now{
    .where     = where_,
    .aside     = whole(aside),
    .done      = whole(done_),
    .left      = whole(left),
    .time_left = std::chrono::seconds{std::lround(share * static_cast<float>(on.takes().count()))},
  };
  const auto next =
    std::ranges::find_if(on.turns(), [&](const route_turn& t) { return on.along(t.at) > done_; });
  if (next != on.turns().end()) {
    now.next    = &*next;
    now.to_next = whole(on.along(next->at) - done_);
  }
  return now;
}

}  // namespace watch
