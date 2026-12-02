// The library is usable in a program built with -fno-exceptions and -fno-rtti, as
// microcontroller projects are: this file is compiled with both (see CMakeLists.txt).
// It uses each part that has compile-time checks, since those are what used `throw`.
#include <crui/crui.hpp>

#include "check.hpp"

#include <cstring>

namespace {

using namespace crui::units;

constinit crui::state ticks{crui::counter{}};
constinit crui::computed some{[](crui::counter c) { return c.value > 0; }, ticks};

constexpr auto ui = crui::column({.size = {320 * px, 240 * px}})[
    crui::label({.id = "count", .text = crui::bind(ticks, "{} ticks")}),
    crui::arc({.id = "dial", .range = {0, 240}, .value = 120}),
    crui::label({.id = "note", .hidden = crui::bind(some), .text = "none yet"})];

crui::task<> run(crui::view<"arc"> dial) {
  co_await crui::sleep(50 * ms);
  ++ticks;
  dial.set<"value">(60);
}

}  // namespace

int main() {
  lv_init();
  lv_test_display_create(320, 240);
  {
    auto root = crui::mount<ui>(crui::screen_active());
    check(root.has_value());
    if (root) {
      check(crui::spawn(run(root->get<"dial">())));
      lv_test_wait(100);
      check(ticks.get().value == 1 && some.get());
      check(root->get<"dial">().get<"value">() == 60);
      check(std::strcmp(root->get<"count">().get<"text">(), "1 ticks") == 0);
    }
  }
  some.reset();
  ticks.reset();
  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
