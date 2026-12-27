#include <crui/features.hpp>

// A feature that does not say what it is.
struct features {
  struct basket {
    static constexpr crui::use_case add{.says = "A tap on a thing puts it into the basket"};
  };
};

constexpr auto cases = crui::traced_cases<features>;
