#include <crui/crui.hpp>
struct quiet {
  crui::in_loop<quiet> loop;
  explicit quiet(crui::application& app) : loop{app, *this} {}
};
void run(crui::application& app) { quiet q{app}; }
