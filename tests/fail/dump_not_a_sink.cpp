#include <crui/crui.hpp>
#include <crui/runtime.hpp>
#include <string>
void f(crui::obj screen) {
  std::string text;
  crui::runtime<"label">::dump(screen, text);
}
