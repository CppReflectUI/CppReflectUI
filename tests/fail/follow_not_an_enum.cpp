// A display follows the state of an enum: its values name the themes.
#include <crui/crui.hpp>
#include <crui/signal.hpp>

constinit crui::state<crui::counter> count{crui::counter{}};
constinit crui::frame<64, 48> frame;

void f(crui::application& app) {
  crui::display display{app, frame};
  display.follow(count, {crui::signal::day, crui::signal::dark});
}

int main() {}
