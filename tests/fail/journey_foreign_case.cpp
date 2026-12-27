#include <crui/features.hpp>

// A journey that verifies a case of no feature of the struct given.
struct features {
  struct basket {
    static constexpr crui::feature about{.title = "The basket", .tells = "What the buyer has chosen."};
    static constexpr crui::use_case add{.says = "A tap on a thing puts it into the basket"};
  };
};

constexpr crui::use_case alone{.says = "A case that stands in no feature"};
void a_sale();

struct journeys {
  static constexpr crui::journey<&a_sale, features::basket::add, alone> sale{.title = "A sale"};
};

constexpr auto links = crui::traced_links<features, journeys>;
