// A crui::on is a constant style; a value that follows a state is not.
#include <crui/crui.hpp>

constinit crui::state faded{crui::percent{50}};
constexpr auto ui =
  crui::button({.style = crui::on("pressed", {.opa = crui::bind(faded)})});

int main() {}
