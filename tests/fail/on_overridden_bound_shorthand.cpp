// A constant layer refuses a bound shorthand even when its long forms override it.
#include <crui/crui.hpp>

constinit crui::state zoom{crui::counter{256}};
constexpr auto s = crui::on("pressed", {
  .transform_scale = crui::bind(zoom),
  .transform_scale_x = crui::raw(128),
  .transform_scale_y = crui::raw(128),
});

int main() {}
