// A crui::on is a constant style: a shorthand that follows a state is refused as its long forms are.
#include <crui/crui.hpp>

constinit crui::state zoom{crui::counter{256}};
constexpr auto ui =
  crui::button({.style = crui::on("pressed", {.transform_scale = crui::bind(zoom)})});

int main() {}
