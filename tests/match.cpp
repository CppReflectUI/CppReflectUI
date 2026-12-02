// crui::match is constexpr, so most of its tests are static assertions.
#include <crui/crui.hpp>

#include "check.hpp"

#include <cstring>
#include <vector>

namespace {

enum class mode { off, eco, sport };

constexpr const char* name_of(mode m) {
  return crui::match(m)(crui::is<mode::off>.then([] { return "Off"; }),
                      crui::is<mode::eco>.then([] { return "Eco"; }),
                      crui::is<mode::sport>.then([] { return "Sport"; }));
}

// How error messages write a value.
static_assert(crui::detail::number_text(0) == "0" && crui::detail::number_text(1) == "1");
static_assert(crui::detail::number_text(7) == "7" && crui::detail::number_text(10) == "10");
static_assert(crui::detail::number_text(105) == "105" && crui::detail::number_text(-42) == "-42");
static_assert(crui::detail::value_text(mode::eco) == "eco" && crui::detail::value_text(static_cast<mode>(9)) == "(not an enumerator)");
static_assert(crui::detail::value_text(true) == "true" && crui::detail::value_text(false) == "false");
static_assert(crui::detail::value_text(-3) == "-3" && crui::detail::value_text(nullptr) == "(a value)");

// An enumerator is found by its value, whatever the order of declaration.
enum class unordered { high = 2, low = 1 };
static_assert(crui::detail::value_text(unordered::low) == "low" && crui::detail::value_text(unordered::high) == "high");
static_assert(crui::detail::value_text(mode::off) == "off" && crui::detail::value_text(mode::sport) == "sport");

// The checks behind the error messages.
static_assert(crui::detail::contains(std::vector<int>{3, 1}, 1) && !crui::detail::contains(std::vector<int>{3, 1}, 2));
static_assert(crui::detail::duplicate_problem(std::vector<int>{4, 5}).empty());
static_assert(crui::detail::duplicate_problem(std::vector<int>{4, 5, 4}) == "crui::match has two arms for 4. Each value needs exactly one.");
static_assert(crui::detail::duplicate_problem(std::vector<int>{5, 4, 4}) == "crui::match has two arms for 4. Each value needs exactly one.");

static_assert(std::string_view(name_of(mode::off)) == "Off");
static_assert(std::string_view(name_of(mode::sport)) == "Sport");

// Several values in one arm, and a handler that takes the value.
constexpr int power(mode m) {
  return crui::match(m)(crui::is<mode::off>.then([] { return 0; }),
                      crui::is<mode::eco, mode::sport>.then([](mode x) { return x == mode::eco ? 60 : 100; }));
}
static_assert(power(mode::off) == 0 && power(mode::eco) == 60 && power(mode::sport) == 100);

// Other types need crui::otherwise; bool is covered by its two values.
constexpr int bucket(int n) {
  return crui::match(n)(crui::is<1, 2>.then([] { return 0; }), crui::is<3>.then([] { return 1; }),
                      crui::otherwise.then([](int v) { return v; }));
}
static_assert(bucket(1) == 0 && bucket(2) == 0 && bucket(3) == 1 && bucket(42) == 42);

constexpr char letter(bool on) {
  return crui::match(on)(crui::is<true>.then([] { return 'y'; }), crui::is<false>.then([] { return 'n'; }));
}
static_assert(letter(true) == 'y' && letter(false) == 'n');

// The arms may return different types that have a common one, or nothing at all.
static_assert(std::is_same_v<decltype(crui::match(1)(crui::is<1>.then([] { return 1; }),
                                                   crui::otherwise.then([] { return 2.5; }))),
                             double>);

// LVGL's own C enums work the same way.
constexpr bool is_horizontal(lv_flex_flow_t flow) {
  return crui::match(flow)(crui::is<LV_FLEX_FLOW_ROW, LV_FLEX_FLOW_ROW_WRAP, LV_FLEX_FLOW_ROW_REVERSE,
                                LV_FLEX_FLOW_ROW_WRAP_REVERSE>.then([] { return true; }),
                         crui::otherwise.then([] { return false; }));
}
static_assert(is_horizontal(LV_FLEX_FLOW_ROW) && !is_horizontal(LV_FLEX_FLOW_COLUMN));

}  // namespace

int main() {
  // Arms that return nothing, with captures, at run time.
  int offs = 0, others = 0;
  for (mode m : {mode::off, mode::eco, mode::off, mode::sport})
    crui::match(m)(crui::is<mode::off>.then([&] { ++offs; }), crui::otherwise.then([&] { ++others; }));
  check(offs == 2 && others == 2);
  check(std::strcmp(name_of(mode::eco), "Eco") == 0);

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
