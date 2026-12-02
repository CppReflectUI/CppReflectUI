#include <crui/crui.hpp>
#include <crui/runtime.hpp>
#include <string>
void f(const crui::runtime<"label">::loaded& screen) {
  std::string text;
  screen.dump(text);
}
