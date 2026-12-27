#include <crui/features.hpp>

// A journey that names the feature in the place of one of its cases.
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
  static constexpr crui::journey<&a_sale, features::basket::about> sale{.title = "A sale"};
};
