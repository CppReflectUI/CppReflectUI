// A desk check of the route's reader and its question, with an invented route in the open sea.
#include "route_answer.hpp"

#include <cstdio>
#include <string>
#include <string_view>

namespace {

using namespace std::string_view_literals;
using watch::ground_place;
using watch::turn_kind;

route_answer::workspace work;
watch::route route;

// Five points; the line was encoded by a program of its own. Its backslash, if any, is written as JSON does.
constexpr auto sea_line = R"(~nk`_@_~uhvI_|B??ozDn}@??g{C)"sv;

std::string answer(std::string_view line, std::string_view maneuvers, std::string_view time = "93.7") {
  return R"({"trip":{"locations":[{"type":"break"}],"legs":[{"maneuvers":[)" + std::string{maneuvers} +
         R"(],"summary":{"time":1,"length":2},"shape":")" + std::string{line} + R"("}],"summary":{"time":)" +
         std::string{time} + R"(,"length":0.9},"status":0}})";
}
std::string maneuver(int type, int at, std::string_view more = "") {
  return R"({"type":)" + std::to_string(type) + R"(,"begin_shape_index":)" + std::to_string(at) +
         std::string{more} + "}";
}
bool reads(const std::string& text) { return route_answer::read(text, work, route); }
bool reads_none(const std::string& text) { return !reads(text) && !route.held(); }

int the_line() {
  if (!reads(answer(sea_line, maneuver(4, 4)))) return 1;
  constexpr ground_place first{-16'800'000, 179'990'000}, last{-16'799'000, 179'995'500};
  if (route.line().size() != 5 || route.line().front() != first || route.line().back() != last) return 2;
  if (route.takes() != std::chrono::seconds{93}) return 3;
  // The farthest places there are, and one step beyond each.
  if (!reads(answer("_gdtjD~niivI~niivI__tsmT", ""))) return 4;
  if (!reads_none(answer("agdtjD?`gdtjD?", "")) || !reads_none(answer("?aoiivI?`oiivI", ""))) return 5;
  return 0;
}

int the_turns() {
  const std::string all = maneuver(1, 0) + "," + maneuver(15, 1, R"(,"street_names":["Quay \"A\"","B 2"])") + "," +
                          maneuver(8, 2) + "," +
                          maneuver(26, 2, R"(,"street_names":["Long"],"begin_street_names":["Pier\/1"])") + "," +
                          maneuver(27, 3) + "," + maneuver(99, 3) + "," + maneuver(4, 4);
  if (!reads(answer(sea_line, all))) return 11;
  const auto turns = route.turns();
  if (turns.size() != 3) return 12;
  if (turns[0].at != 1 || turns[0].kind != turn_kind::left || turns[0].street != R"(Quay "A")"sv) return 13;
  if (turns[1].kind != turn_kind::roundabout || turns[1].street != "Pier/1"sv) return 14;
  if (turns[2].at != 4 || turns[2].kind != turn_kind::arrive || turns[2].street != ""sv) return 15;
  return 0;
}

// The street of a route whose one turn has this name.
std::string_view street(std::string_view name) {
  reads(answer(sea_line, maneuver(10, 1, R"(,"street_names":[")" + std::string{name} + R"("])")));
  return route.turns().empty() ? "none"sv : std::string_view{route.turns()[0].street};
}

int the_streets() {
  if (street(R"(Stra\u00dfe \u0141\u20ac)") != "Straße Ł€"sv || street("Straße") != "Straße"sv) return 21;
  // Half of a pair is left out, and so is a zero, which would end the text.
  if (street(R"(A\ud83d\ude00B)") != "AB"sv || street(R"(A\u0000B)") != "AB"sv) return 22;
  // A name that is too long ends with a whole character, however it is written.
  const std::string long_name(watch::street_bytes - 2, 'x');
  if (street(long_name + "ßy") != long_name || street(long_name + R"(\u00dfy)") != long_name) return 23;
  if (street(long_name + "yz") != long_name + "y") return 24;
  return 0;
}

int what_is_no_route() {
  if (!reads_none("not an answer") || !reads_none("{}") || !reads_none("")) return 31;
  if (!reads_none(R"({"error_code":442,"error":"No path could be found for input","status_code":400})")) return 32;
  if (!reads_none(answer("", "")) || !reads_none(answer(sea_line.substr(0, 9), ""))) return 33;
  // A letter the encoding has not, and a number with more letters than a place needs.
  if (!reads(answer("????", "")) || !reads_none(answer("??\x7f??", "")) || !reads_none(answer("??_______??", "")))
    return 34;
  if (!reads_none(answer(sea_line, maneuver(10, 5))) || !reads_none(answer(sea_line, maneuver(10, -1)))) return 35;
  if (!reads_none(answer(sea_line, R"({"type":10})")) || !reads_none(answer(sea_line, "", "-1"))) return 36;
  if (!reads_none(answer(sea_line, "", R"("soon")")) || !reads_none(answer(sea_line, "", "1e300"))) return 37;
  return 0;
}

int what_is_too_long() {
  std::string still{sea_line.substr(0, 14)};
  for (std::size_t i = 1; i < watch::most_route_points; ++i) still += "??";
  if (!reads(answer(still, "")) || route.line().size() != watch::most_route_points) return 39;
  if (!reads_none(answer(still + "??", ""))) return 40;
  std::string many = maneuver(10, 1);
  for (std::size_t i = 1; i < watch::most_route_turns; ++i) many += "," + maneuver(10, 1);
  if (!reads(answer(sea_line, many)) || !reads_none(answer(sea_line, many + "," + maneuver(10, 1)))) return 41;
  return 0;
}

int what_was_cut() {
  const std::string whole = answer(sea_line, maneuver(10, 1));
  for (std::size_t i = 0; i < whole.size(); ++i)
    if (!reads_none(whole.substr(0, i))) return 42;
  return 0;
}

int the_question() {
  using watch::travel;
  char text[256];
  constexpr ground_place from{-250'000, 179'990'000}, to{90'000'000, -7};
  const auto length = route_answer::question(from, to, travel::by_bike, text);
  constexpr auto asked =
    R"({"locations":[{"lat":-0.250000,"lon":179.990000},{"lat":90.000000,"lon":-0.000007}],"costing":"bicycle","directions_type":"maneuvers"})"sv;
  if (!length || std::string_view{text, *length} != asked) return 51;
  if (!route_answer::question(from, to, travel::on_foot, text)) return 52;
  if (!std::string_view{text}.contains(R"("costing":"pedestrian")"sv)) return 53;
  // Room for the text and its end, and one character less.
  const std::span<char> room = std::span{text}.first(asked.size() + 1);
  if (!route_answer::question(from, to, travel::by_bike, room)) return 54;
  return route_answer::question(from, to, travel::by_bike, room.first(asked.size())) ? 55 : 0;
}

// Valhalla says with 400 that no way leads there. What it cannot say now is asked again: a server in trouble, one
// that wants fewer requests, and no answer at all.
int what_an_answer_means() {
  using route_answer::meant_by;
  if (meant_by(200, true) != watch::answer::a_route) return 60;
  if (meant_by(200, false) != watch::answer::no_route || meant_by(400, false) != watch::answer::no_route) return 61;
  for (const int status : {0, 429, 502, 503})
    if (meant_by(status, false) != watch::answer::nothing) return 62;
  return 0;
}

}  // namespace

int main() {
  for (const auto check : {the_line, the_turns, the_streets, what_is_no_route, what_is_too_long, what_was_cut, the_question, what_an_answer_means})
    if (const int wrong = check(); wrong != 0) {
      std::printf("check %d\n", wrong);
      return wrong;
    }
  std::puts("ok");
  return 0;
}
