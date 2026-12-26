// Built with CPPREFLECTUI_PAGE_MEMORY: shows every screen of examples/watch in turn, and checks that
// each page fits the block the compiler gave it. It prints, for each block, its size and the most of it
// the page used, so that the compiler's sum can be compared with what LVGL allocated.
#include "check.hpp"

#include <watch/calendar.hpp>
#include <watch/shell.hpp>
#include <watch/state.hpp>
#include <watch/wifi.hpp>

#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/pointer.hpp>
#include <crui/signal.hpp>

#include <array>
#include <cstdio>
#include <meta>
#include <string_view>
#include <vector>

namespace {
using namespace crui::units;
constinit crui::frame<watch::across, watch::across> frame;

// A block may be at most half as large again as its page's peak: a larger one wastes the board's memory.
constexpr std::size_t most_block_in_halves_of_peak = 3;

constexpr int steps_to_settle = 100;  // one second at 10 ms: every transition and animation of a screen ends

void settle(crui::application& app) {
  for (int i = 0; i < steps_to_settle; ++i) app.advance(10 * ms), app.step();
}

struct screen_entry {
  watch::screen value;
  const char* name;
};

// Every screen of the watch, in the order of its enumerators.
constexpr auto screens = std::define_static_array([] consteval {
  std::vector<screen_entry> all;
  for (auto e : std::meta::enumerators_of(^^watch::screen))
    all.push_back({std::meta::extract<watch::screen>(e), std::define_static_string(std::meta::identifier_of(e))});
  return all;
}());

void report(std::string_view screen) {
  std::array<crui::detail::page_block_report, 16> blocks{};
  const std::size_t n = crui::detail::page_blocks(blocks.data(), blocks.size());
  for (std::size_t i = 0; i < n; ++i) {
    const auto& b = blocks[i];
    std::printf("%-15.*s block %p: size %6zu, peak %6zu (%3zu%%), spilled %5zu, live %4zu\n",
                static_cast<int>(screen.size()), screen.data(), b.memory, b.size, b.use.peak,
                b.size == 0 ? 0 : b.use.peak * 100 / b.size, b.use.spilled, b.use.live);
    check(b.use.spilled == 0);
    check(b.use.peak == 0 || 2 * b.size <= most_block_in_halves_of_peak * b.use.peak);
  }
}
}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame, crui::signal::dark};
  crui::encoder knob{display};
  crui::pointer finger{display};
  if (!watch::start(display.screen())) return 1;
  watch::set_sample_calendar();  // a full day in the agenda
  watch::set_sample_wifi();  // networks in reach: their rows are built with the page
  settle(app);
  for (const screen_entry& s : screens) {
    watch::nav.go(s.value);
    settle(app);
    report(std::string_view{s.name});
  }
  watch::nav.home();
  settle(app);
  // Every page was built in its block, and LVGL freed all of each page that ended: an object LVGL made
  // while a page was built and kept afterwards would hold its block for ever.
  check(crui::detail::pages_built_outside_blocks() == 0);
  std::array<crui::detail::page_block_report, 16> blocks{};
  const std::size_t n = crui::detail::page_blocks(blocks.data(), blocks.size());
  for (std::size_t i = 0; i < n; ++i) check(!blocks[i].abandoned);
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
