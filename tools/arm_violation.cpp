// A violated precondition on the Cortex-M4 stops the program at once, with the semantic and the terminate of
// cmake/arm/toolchain.cmake (quick_enforce, terminate = abort). tools/arm-run.sh runs it and wants "violating"
// and never "not stopped".
#include <crui/crui.hpp>

#include <cstdint>
#include <cstdio>

int main() {
  volatile std::uint32_t too_large = 0x1000000;  // volatile: the compiler cannot fold the check away
  std::printf("violating\n");
  const lv_color_t c = crui::rgb(too_large);
  std::printf("not stopped %d\n", c.red);
  return 0;
}
