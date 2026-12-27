#include <crui/features.hpp>

// A case says that nothing verifies it, and a journey does.
struct features {
  struct basket {
    static constexpr crui::feature about{.title = "The basket", .tells = "What the buyer has chosen."};
    static constexpr crui::use_case add{.says = "A tap on a thing puts it into the basket"};
    static constexpr crui::edge_case empty{.says = "An empty basket says so", .proof = crui::unverified<"not yet">};
    static constexpr crui::edge_case full{.says = "A full basket takes no more", .proof = crui::unverified<"needs a full shop">};
  };
};

void a_sale();
int a_count();

struct journeys {
  static constexpr crui::journey<&a_sale, features::basket::add, features::basket::empty> sale{.title = "A sale"};
};
static_assert(crui::every_case_is_verified<features, journeys>());
