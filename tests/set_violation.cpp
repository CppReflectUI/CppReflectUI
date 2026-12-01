// What view.set refuses at run time with a contract: a property that takes several values cannot follow a state,
// and set<"value", "range"> needs a widget. Run with the case's name, it breaks the rule.
#include <lv/lv.hpp>

#include <cstdio>
#include <cstring>

namespace {

constinit lv::state<lv::counter> level{lv::counter{3}};
constinit lv::frame<64, 64> frame;

}  // namespace

int main(int argc, char** argv) {
  lv::application app;
  lv::display display{app, frame};
  if (argc == 2 && std::strcmp(argv[1], "several_values") == 0) {
    auto arc = display.screen().add<"arc">();
    arc.set({.range = lv::bind(level)});
    std::printf("no contract violation\n");
    return 0;
  }
  if (argc == 2 && std::strcmp(argv[1], "names_of_nothing") == 0) {
    lv::view<"arc"> nothing{};
    nothing.set<"value", "range">(10, {0, 100});
    std::printf("no contract violation\n");
    return 0;
  }
  std::printf("usage: set_violation several_values | names_of_nothing\n");
  return 2;
}
