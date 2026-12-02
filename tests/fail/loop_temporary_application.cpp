#include <crui/crui.hpp>
struct source {
  void poll() {}
};
void run(source& s) { crui::in_loop<source> loop{crui::application{}, s}; }
