#include <crui/features.hpp>

// A journey whose first argument is no function.
struct features {
  struct basket {
    static constexpr crui::feature about{.title = "The basket", .tells = "What the buyer has chosen."};
    static constexpr crui::use_case add{.says = "A tap on a thing puts it into the basket"};
    static constexpr crui::edge_case empty{.says = "An empty basket says so"};
    static constexpr crui::edge_case full{.says = "A full basket takes no more"};
  };
};

void a_sale();
int a_count();

struct journeys {
  static constexpr crui::journey<1, features::basket::add> sale{.title = "A sale"};
};
