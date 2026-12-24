#pragma once

// A route, and where the wearer is on it: what is left to the next turn and to the end, and whether the
// wearer left it. The arithmetic alone, with no screen, no board and no service that made the route.

#include <array>
#include <chrono>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <span>

namespace watch {

struct metres {
  int value                                                       = 0;
  friend constexpr auto operator<=>(const metres&, const metres&) = default;
};

// A place in millionths of a degree.
struct ground_place {
  std::int32_t latitude  = 0;
  std::int32_t longitude = 0;

  friend constexpr bool operator==(const ground_place&, const ground_place&) = default;
};

//! [route]
enum class turn_kind {
  ahead,
  roundabout,
  slight_left,
  left,
  sharp_left,
  slight_right,
  right,
  sharp_right,
  back,
  arrive
};

inline constexpr std::size_t street_bytes = 48;

struct route_turn {
  std::size_t at = 0;  // the point of the line where it is
  turn_kind kind = turn_kind::ahead;
  char street[street_bytes]{};  // that it leads into
};

inline constexpr std::size_t most_route_points = 4000;
inline constexpr std::size_t most_route_turns  = 200;

class route {
 public:
  // Copies the line, its turns in the order of the way, and how long the whole of it takes. False, and no
  // route is held, when it has fewer than two points, does not fit, or a turn is out of order or off the line.
  bool take(
    std::span<const ground_place> line, std::span<const route_turn> turns,
    std::chrono::seconds takes
  );
  void drop();
  bool held() const { return points_ > 0; }

  std::span<const ground_place> line() const { return std::span{line_}.first(points_); }
  std::span<const route_turn> turns() const { return std::span{turns_}.first(turns_held_); }
  std::chrono::seconds takes() const { return takes_; }
  // How far along the way a point lies, in metres.
  float along(std::size_t point) const { return along_[point]; }
  float length() const { return points_ == 0 ? 0 : along_[points_ - 1]; }

 private:
  std::array<ground_place, most_route_points> line_{};
  std::array<float, most_route_points> along_{};
  std::array<route_turn, most_route_turns> turns_{};
  std::size_t points_     = 0;
  std::size_t turns_held_ = 0;
  std::chrono::seconds takes_{};
};
//! [route]

//! [progress]
enum class wearer_is {
  off_the_route,  // also before the first place on it
  on_the_route,
  there
};

struct route_progress {
  wearer_is where = wearer_is::off_the_route;
  metres aside{};                    // from the nearest part of the route that may be next
  metres done{};                     // of the way
  metres left{};                     // to the end
  std::chrono::seconds time_left{};  // at the pace the route was planned with
  const route_turn* next = nullptr;  // none after the last
  metres to_next{};
};

// Follows the places of one route, in the order they come. A route is new: make a new follower.
class route_follower {
 public:
  route_progress follow(const route& on, ground_place at);

 private:
  float look_for(const route& on, ground_place at);
  float keep_up(const route& on, ground_place at);
  route_progress say(const route& on, float aside) const;

  float done_       = 0;  // the furthest place reached
  int far_in_a_row_ = 0;
  wearer_is where_  = wearer_is::off_the_route;
};
//! [progress]

}  // namespace watch
