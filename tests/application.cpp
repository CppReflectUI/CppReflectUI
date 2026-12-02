// crui::application owns LVGL's lifetime and its loop. crui::display owns a display
// and tells a panel what was drawn.
//
//   application          runs the checks
//   application twice    starts a second application: must end with a contract violation

#include <crui/host.hpp>
#include <crui/crui.hpp>

#include "check.hpp"

#include <chrono>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>

namespace {

using namespace crui::units;

static_assert(!std::is_copy_constructible_v<crui::application>);
static_assert(!std::is_copy_constructible_v<crui::display>);
static_assert(crui::frame<64, 48>::width == 64 && crui::frame<64, 48>::height == 48);
static_assert(crui::band<64, 48, 8>::lines == 8);
static_assert(crui::area{} == crui::area{0, 0, 0, 0});
static_assert(sizeof(crui::band<64, 48, 8>) < sizeof(crui::frame<64, 48>));

constexpr auto ui = crui::column({.size = {64 * px, 48 * px}})[crui::label({.id = "title", .text = "Hi"})];

// A clock and a wait that the test controls.
constinit std::uint32_t now_ms = 0;
constinit int idled = 0;
constinit int idled_at_quit = -1;

crui::duration test_clock() { return {now_ms}; }

void test_idle(crui::duration) {
  ++idled;
  now_ms += 5;
}

crui::task<> stop_plainly(crui::application& app) {
  co_await crui::sleep(10 * ms);
  app.quit();
}

crui::task<> stop_after(crui::application& app, crui::duration wait, int result) {
  co_await crui::sleep(wait);
  idled_at_quit = idled;
  app.quit(result);
}

void starts_and_stops() {
  check(!lv_is_initialized());
  for (int i = 0; i < 2; ++i) {  // LVGL can start again after it stopped
    crui::application app;
    check(lv_is_initialized());
  }
  check(!lv_is_initialized());
}

void time_is_told() {
  crui::application app;
  const std::uint32_t before = lv_tick_get();
  app.advance(7 * ms);
  check(lv_tick_get() - before == 7);
}

void time_comes_from_a_clock() {
  now_ms = 100;
  crui::application app{{.clock = &test_clock}};
  check(lv_tick_get() == 100);
  now_ms = 250;
  check(lv_tick_get() == 250);
}

void runs_until_quit() {
  now_ms = 0;
  idled = 0;
  crui::application app{{.clock = &test_clock, .idle = &test_idle}};

  crui::spawn(stop_after(app, 50 * ms, 7));
  check(app.run() == 7);
  check(now_ms >= 50);            // the time passed in the waits between the steps
  check(idled > 0);
  check(idled == idled_at_quit);  // no wait after quit()

  crui::spawn(stop_after(app, 20 * ms, 3));  // run() can be called again
  check(app.run() == 3);

  crui::spawn(stop_plainly(app));  // quit() without a result means 0
  check(app.run() == 0);
}

void runs_on_the_hosts_clock() {
  crui::application app{crui::host};
  const std::uint32_t before = lv_tick_get();
  crui::spawn(stop_after(app, 30 * ms, 5));
  check(app.run() == 5);
  check(lv_tick_get() - before >= 30);
}

// The host's wait is short even when nothing is due for long, so that input is seen.
void the_hosts_wait_is_short() {
  const auto before = std::chrono::steady_clock::now();
  crui::host.idle(crui::duration{2000});
  check(std::chrono::steady_clock::now() - before < std::chrono::milliseconds{500});
}

bool one_value(std::span<const std::byte> bytes) {
  for (std::byte b : bytes)
    if (b != bytes[0]) return false;
  return true;
}

// Draws what is due: the screen is refreshed about every 33 ms.
void refresh(crui::application& app) {
  app.advance(50 * ms);
  app.step();
}

constinit crui::frame<64, 48> frame;
constinit int changes = 0;
constinit long changed_pixels = 0;

void changed(crui::area where) {
  ++changes;
  changed_pixels += static_cast<long>(where.width) * where.height;
}

struct change_log {
  crui::area last;
  int calls = 0;
  void operator()(crui::area where) {
    last = where;
    ++calls;
  }
};

void a_frame_holds_the_picture() {
  crui::application app;
  {
    crui::display display{app, frame};
    check(display.width() == 64 && display.height() == 48);
    check(display.screen().raw() == lv_screen_active());
    check(display.raw() == lv_display_get_default());
    auto root = crui::mount<ui>(display.screen());
    check(root.has_value());
    const std::size_t pixel = lv_color_format_get_size(LV_COLOR_FORMAT_NATIVE);
    check(crui::frame<64, 48>::stride == 64 * pixel);
    check(frame.bytes().size() == 64 * 48 * pixel);
    check(frame.bytes().data() == frame.memory);
    check(one_value(frame.bytes()));  // nothing is drawn yet
    refresh(app);
    check(!one_value(frame.bytes()));  // the text on its background
  }
  check(lv_display_get_default() == nullptr);  // the display ended with its object
}

void a_frame_names_what_changed() {
  crui::application app;
  changes = 0;
  changed_pixels = 0;
  {
    crui::display display{app, frame, &changed};
    auto root = crui::mount<ui>(display.screen());
    refresh(app);
    check(changes >= 1);
    check(changed_pixels >= 64L * 48);  // the first drawing covers the screen

    const int before = changes;
    root->get<"title">().set({.text = "Ho"});
    refresh(app);
    check(changes > before);  // only when something changed
    const int after = changes;
    refresh(app);
    check(changes == after);
  }
  {
    change_log log;
    crui::display display{app, frame, log};  // a named object instead of a function
    auto root = crui::mount<ui>(display.screen());
    refresh(app);
    check(log.calls >= 1);
    check(log.last == crui::area{0, 0, 64, 48});
  }
}

constinit crui::band<64, 48, 8> band;

struct pieces {
  long pixels = 0;
  std::size_t bytes = 0;
  int calls = 0;
  int tallest = 0;
  bool inside = true;
  void operator()(crui::area where, std::span<const std::byte> piece) {
    ++calls;
    pixels += static_cast<long>(where.width) * where.height;
    bytes += piece.size();
    tallest = where.height > tallest ? where.height : tallest;
    inside = inside && where.x >= 0 && where.y >= 0 && where.x + where.width <= 64 && where.y + where.height <= 48;
  }
};

constinit pieces sent_to_function{};
void send(crui::area where, std::span<const std::byte> piece) { sent_to_function(where, piece); }

void expect_whole_screen(const pieces& got) {
  const std::size_t pixel = lv_color_format_get_size(LV_COLOR_FORMAT_NATIVE);
  check(got.calls >= 6);  // 48 lines, at most 8 at a time
  check(got.tallest <= 8);
  check(got.inside);
  check(got.pixels == 64L * 48);
  check(got.bytes == 64u * 48u * pixel);
}

void a_band_hands_over_pieces() {
  crui::application app;
  {
    pieces panel;
    crui::display display{app, band, panel};
    check(display.width() == 64 && display.height() == 48);
    auto root = crui::mount<ui>(display.screen());
    refresh(app);
    expect_whole_screen(panel);
  }
  {
    sent_to_function = {};
    crui::display display{app, band, &send};
    auto root = crui::mount<ui>(display.screen());
    refresh(app);
    expect_whole_screen(sent_to_function);
  }
}

void the_heap_is_measured() {
  crui::application app;
  const crui::heap_use before = app.heap();
  check(before.total > 0 && before.used > 0 && before.used < before.total);
  check(before.largest_free <= before.total - before.used);
  lv_mem_monitor_t lvgl;
  lv_mem_monitor(&lvgl);
  check(before.used == lvgl.total_size - lvgl.free_size);

  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  const crui::heap_use after = app.heap();
  check(after.used > before.used);
  check(after.used < after.total);
}

int violates(const char* name) {
  if (std::strcmp(name, "twice") == 0) {
    crui::application first;
    crui::application second;
    return 1;
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2) {
    std::printf("no contract violation: %d\n", violates(argv[1]));
    return 0;
  }
  starts_and_stops();
  time_is_told();
  time_comes_from_a_clock();
  runs_until_quit();
  runs_on_the_hosts_clock();
  the_hosts_wait_is_short();
  a_frame_holds_the_picture();
  a_frame_names_what_changed();
  a_band_hands_over_pieces();
  the_heap_is_measured();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
