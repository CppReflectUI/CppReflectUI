// What the printer panel (examples/ports/slint/printer) costs while it runs: the heap it holds
// after the home page and after the Print page are open, and what one change of the queue does
// to the widgets that exist: how many are deleted, how many are made, how many heap blocks the
// change leaves behind. The numbers are printed for docs/port-slint-printer.md.

#include "check.hpp"
#include "page_memory_use.hpp"

#include <crui/crui.hpp>
#include <crui/shown.hpp>
#include <pages.hpp>
#include <queue.hpp>
#include <scenes.hpp>
#include <shell.hpp>

#include <cstdio>
#include <vector>

namespace {

using namespace printer;

constinit crui::frame<window_width, window_height> frame;

lv_mem_monitor_t heap() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m;
}

std::size_t used_bytes() {
  const lv_mem_monitor_t m = heap();
  return m.total_size - m.free_size;
}

void collect(lv_obj_t* w, std::vector<crui::weak<crui::obj>>& out) {
  out.emplace_back(crui::obj{w});
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(w); ++i) collect(lv_obj_get_child(w, static_cast<std::int32_t>(i)), out);
}

std::size_t widgets(crui::obj screen) {
  std::vector<crui::weak<crui::obj>> all;
  collect(screen.raw(), all);
  return all.size();
}

struct change {
  std::size_t deleted;
  std::size_t made;
  long blocks;  // heap blocks in use after the change, minus before
  long bytes;   // heap bytes in use after the change, minus before
};

// Runs `f`, and tells which widgets of the screen it deleted and made.
template <class F>
change measured(crui::application& app, crui::obj screen, F f) {
  // The drawing makes and frees heap blocks of its own, so it is stopped while the change runs.
  app.step();
  lv_timer_pause(lv_display_get_refr_timer(lv_display_get_default()));
  std::vector<crui::weak<crui::obj>> before;
  collect(screen.raw(), before);
  const lv_mem_monitor_t was = heap();
  f();
  const lv_mem_monitor_t now = heap();
  lv_timer_resume(lv_display_get_refr_timer(lv_display_get_default()));
  std::size_t deleted = 0;
  for (const auto& w : before) deleted += w.expired() ? std::size_t{1} : std::size_t{0};
  const std::size_t after = widgets(screen);
  return {deleted, after - (before.size() - deleted),
          static_cast<long>(now.used_cnt) - static_cast<long>(was.used_cnt),
          static_cast<long>(now.total_size - now.free_size) - static_cast<long>(was.total_size - was.free_size)};
}

void show(const char* what, const change& c) {
  std::printf("%-22s deleted %2zu, made %2zu, blocks %+ld, bytes %+ld\n", what, c.deleted, c.made, c.blocks, c.bytes);
}

void a_second(crui::application& app) {
  for (int step = 0; step < 100; ++step) {
    app.advance(10 * crui::ms);
    app.step();
  }
}

// The heap in use at the moment the settings page is complete: the peak of a switch to it. The
// settings page of the port, with this probe as what runs when it is shown.
std::size_t peak_of_switch = 0;
std::size_t spilled_at_switch = 0;
void probe(crui::detail::shown_slot&) {
  peak_of_switch = used_bytes();
  spilled_at_switch += page_memory_now().spilled;
}
constinit crui::page probed_settings{};

enum class probe_page { home, settings };
constinit crui::state<probe_page> probe_current{probe_page::home};
constexpr auto probe_ui = crui::group({.size = {page_width * crui::px, window_height * crui::px}})[
    crui::shown(probe_current)[crui::is<probe_page::home>(home_page), crui::is<probe_page::settings>(probed_settings)]];

// Switches from the home page to the settings page with crui::shown, which deletes the old page
// first, and tells the peak heap above the empty host. One page is left.
void switch_home_to_settings(crui::obj screen, std::size_t& before, std::size_t& peak, std::size_t& left) {
  probed_settings = settings_page;
  probed_settings.on_shown = &probe;
  probe_current = probe_page::home;
  crui::mounted<probe_ui> host;
  before = used_bytes();
  check(host.mount(screen).has_value());
  probe_current = probe_page::settings;
  crui::settle();
  peak = peak_of_switch;
  left = lv_obj_get_child_count(host.root().raw());
}

// Both pages built at once, as a switch that builds before it deletes would hold them.
void both_pages(crui::obj screen, std::size_t& before, std::size_t& peak) {
  crui::owned<crui::obj> host{crui::obj{lv_obj_create(screen.raw())}};
  alignas(std::max_align_t) static std::byte first[512];
  alignas(std::max_align_t) static std::byte second[512];
  check(home_page.size <= sizeof first && settings_page.size <= sizeof second);
  before = used_bytes();
  check(home_page.mount(first, host.get().raw()) && settings_page.mount(second, host.get().raw()));
  peak = used_bytes();
  settings_page.end(second);
  home_page.end(first);
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  const crui::obj screen = display.screen();
  const std::size_t empty = used_bytes();
  check(start(screen));
  play(app, scenes[0]);
  const std::size_t home = used_bytes();
  const std::size_t home_widgets = widgets(screen);
  play(app, scenes[3]);
  const std::size_t print = used_bytes();
  const std::size_t print_widgets = widgets(screen);
  std::printf("heap: empty %zu, home %zu, print %zu bytes\n", empty, home, print);
  std::printf("widgets: home %zu, print %zu\n", home_widgets, print_widgets);
  check(home > empty && print > home);

  const std::size_t jobs_before = queue.size();
  // Each change twice: the first run makes what later runs share.
  for (int round = 0; round < 2; ++round) {
    const change tick = measured(app, screen, [&] { a_second(app); });
    const change added = measured(app, screen, [] { start_job("New.pdf"); });
    const change cancelled = measured(app, screen, [] { cancel_job(queue[1].id); });
    if (round == 1) {
      show("one second of printing", tick);
      show("a job is added", added);
      show("a job is cancelled", cancelled);
      // Only the widgets of the changed job change: none for a second of printing.
      check(tick.deleted == 0 && tick.made == 0);
      check(added.deleted == 0 && added.made > 0);
      check(cancelled.deleted > 0 && cancelled.made == 0);
      check(added.made == cancelled.deleted);
    }
  }
  check(queue.size() == jobs_before);

  // The switch from the home page to the settings page, and both pages at once. The heap before
  // each is taken with the host empty, so the peak above it is what the pages need at once.
  std::size_t before_switch = 0, before_both = 0, peak_switch = 0, peak_both = 0, left = 0;
  // Twice: the first run makes what later runs share (the decoded pictures, for one).
  for (int round = 0; round < 2; ++round) {
    switch_home_to_settings(screen, before_switch, peak_switch, left);
    both_pages(screen, before_both, peak_both);
  }
  std::printf("home to settings with crui::shown: peak heap %zu bytes, %zu above the empty host\n", peak_switch,
              peak_switch - before_switch);
  std::printf("home and settings at once: peak heap %zu bytes, %zu above the empty host\n", peak_both,
              peak_both - before_both);
  check(left == 1);
  if constexpr (crui::detail::built_with<>.page_memory) {
    // The pages of the switch are in the blocks of their slots, which the shared pool holds whole, so
    // the pool's peak says nothing of them: each page must fit its own block.
    check(spilled_at_switch == 0);
    check(page_memory_now().outside == 0);
  } else {
    check(peak_both - before_both > peak_switch - before_switch);
  }
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
