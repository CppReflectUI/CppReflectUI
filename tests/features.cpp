// crui::feature: the cases of a program's features, the journeys that verify them, and the check that
// every case has one.
//
// editor-check: skip, it checks what the tables hold, and reflection makes them: the stubs have none
#include <crui/features.hpp>

#include <cstdio>
#include <string_view>

namespace {

using namespace std::string_view_literals;

//! [features]
struct features {
  struct basket {
    static constexpr crui::feature about{.title = "The basket", .tells = "What the buyer has chosen."};
    static constexpr crui::use_case add{.says = "A tap on a thing puts it into the basket"};
    static constexpr crui::edge_case empty{.says = "An empty basket says so"};
    static constexpr crui::use_case smell{.says = "The buyer smells the coffee",
                                          .proof = crui::unverified<"needs a nose">};
  };
  struct till {
    static constexpr crui::feature about{.title = "The till", .tells = "Where the buyer pays."};
    static constexpr crui::use_case pay{.says = "A tap on PAY ends the sale"};
  };
};
//! [features]

int sold = 0;
int a_sale(int things) { return sold += things; }
int nothing_chosen(int things) { return things; }
int a_fast_sale(int things) { return sold += 2 * things; }

//! [journeys]
struct journeys {
  static constexpr crui::journey<&a_sale, features::basket::add, features::till::pay> sale{.title = "A sale"};
  static constexpr crui::journey<&nothing_chosen, features::basket::empty> nothing{.title = "Nothing chosen"};
  static constexpr crui::journey<&a_fast_sale, features::till::pay> fast_sale{
    .title = "A sale in a hurry", .place = crui::on_desk<"faster than a till's frame">};
};

static_assert(crui::every_case_is_verified<features, journeys>());
//! [journeys]

constexpr auto cases = crui::traced_cases<features>;
static_assert(cases.size() == 4);
static_assert(cases[0].feature == "basket"sv && cases[0].name == "add"sv && !cases[0].edge && !cases[0].unverified);
static_assert(cases[0].title == "The basket"sv && cases[0].says == "A tap on a thing puts it into the basket"sv);
static_assert(cases[1].name == "empty"sv && cases[1].edge);
static_assert(cases[2].name == "smell"sv && cases[2].unverified && cases[2].why == "needs a nose"sv);
static_assert(cases[3].feature == "till"sv && cases[3].title == "The till"sv && cases[3].why == ""sv);

constexpr auto told = crui::traced_journeys<journeys>;
static_assert(std::same_as<decltype(told), const std::span<const crui::traced_journey<int (*)(int)>>>);
static_assert(told.size() == 3);
static_assert(told[0].name == "sale"sv && told[0].title == "A sale"sv && told[0].desk_only == ""sv);
static_assert(told[1].name == "nothing"sv && told[1].title == "Nothing chosen"sv);
static_assert(told[2].name == "fast_sale"sv && told[2].desk_only == "faster than a till's frame"sv);

constexpr auto links = crui::traced_links<features, journeys>;
static_assert(links.size() == 4);
static_assert(links[0].journey == "sale"sv && links[0].feature == "basket"sv && links[0].name == "add"sv);
static_assert(links[1].journey == "sale"sv && links[1].feature == "till"sv && links[1].name == "pay"sv);
static_assert(links[2].journey == "nothing"sv && links[2].name == "empty"sv);
static_assert(links[3].journey == "fast_sale"sv && links[3].name == "pay"sv);

static_assert(journeys::sale.run == &a_sale);
static_assert(crui::sentence{"four"}.view() == "four"sv && crui::sentence{""}.size == 0);

int failures = 0;
void check(bool held, const char* what) {
  if (held) return;
  std::printf("FAILED: %s\n", what);
  ++failures;
}

// A runner goes through the table: each journey's function is the one its member names, in the order written.
void the_journeys_are_run_from_the_table(int things) {
  sold = 0;
  int ran = 0;
  //! [run]
  for (const auto& one : crui::traced_journeys<journeys>) {
    if (std::string_view{one.desk_only}.empty()) one.run(things);
    ++ran;
  }
  //! [run]
  check(ran == 3, "three journeys in the table");
  check(sold == things, "the sale ran once, and the journey left to the desk did not");
  check(told[2].run(things) == 3 * things, "the third function is the fast sale");
}

void the_cases_are_read_at_run_time() {
  std::size_t edges = 0;
  for (const crui::traced_case& one : cases) edges += one.edge ? 1 : 0;
  check(edges == 1, "one edge case among the cases");
  check(std::string_view{links.back().journey} == "fast_sale", "the last link is the last journey's");
}

}  // namespace

int main(int count, char**) {
  the_journeys_are_run_from_the_table(count + 2);
  the_cases_are_read_at_run_time();
  return failures == 0 ? 0 : 1;
}
