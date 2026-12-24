// What Valhalla answers when it is asked for a route, and the question it is asked. Nothing here knows the
// board or where the service is, so a desk checks it.

#pragma once

#include "guidance.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace route_answer {

// Memory for the points and the turns while an answer is read.
struct workspace {
  std::array<watch::ground_place, watch::most_route_points> line;
  std::array<watch::route_turn, watch::most_route_turns> turns;
};

// Reads the service's answer into `into`. False, and no route is held, when the answer is not a route, lacks a
// part of one or is too long. What asks nothing of the wearer, such as a street that changes its name, is no turn.
bool read(std::string_view answer, workspace& work, watch::route& into);

// Writes the question for a route into `into`, as JSON, and says its length; nothing when it does not fit. It holds
// both exact places: send it as the body of a request, never in an address, and show it on no line of the console.
std::optional<std::size_t> question(
  watch::ground_place from, watch::ground_place to, watch::travel how, std::span<char> into
);

// What an answer means for the guidance: its status (0 when none came), and whether `read` took a route from it.
constexpr watch::answer meant_by(int status, bool is_read) {
  constexpr int ok           = 200;
  constexpr int no_such_path = 400;  // how Valhalla says that no way leads there
  if (is_read) return watch::answer::a_route;
  return status == ok || status == no_such_path ? watch::answer::no_route : watch::answer::nothing;
}

}  // namespace route_answer
