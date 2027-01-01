// The application's loop and what joins it: event sources polled before each step, one of
// them waiting between steps, a window that feeds a pointer and ends run() when it is
// closed, and a display that draws nothing while it is hidden. A fake window stands in for
// SDL, so the test runs everywhere.
#include <crui/crui.hpp>
#include <crui/pointer.hpp>

#include "check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <vector>

namespace {

using namespace crui::units;

constinit crui::frame<160, 120> frame;

enum class close_action { quit, ignore, hide };

// A window as a platform gives one: it joins the loop, is the panel of the display, feeds a
// pointer, and can be closed, hidden and shown. Its "events" are what the test queues.
struct fake_window {
  struct event {
    enum kind { press, release, close } what;
    crui::point at;
  };

  crui::application& app;
  std::vector<event> events;
  crui::display* display = nullptr;
  crui::pointer_feed mouse{};
  close_action on_close = close_action::quit;
  bool hidden = false;
  int polls = 0;
  int waits = 0;
  int drawn = 0;
  crui::in_loop<fake_window> loop;

  explicit fake_window(crui::application& a) : app(a), loop(a, *this) {}

  void poll() {
    ++polls;
    for (const event& e : events) handle(e);
    events.clear();
  }
  void wait(crui::duration) { ++waits; }

  void handle(const event& e) {
    if (e.what == event::close) return closed();
    static_cast<void>(mouse(e.at, e.what == event::press ? crui::pressed : crui::released));
  }
  void closed() {
    if (on_close == close_action::quit) app.quit();
    if (on_close == close_action::hide) hide();
  }

  void operator()(crui::area) { ++drawn; }
  void attach(crui::display& d) { display = &d; }
  void detach(crui::display&) { display = nullptr; }
  void attach(crui::pointer_feed f) { mouse = f; }
  void detach(crui::pointer_feed f) {
    if (mouse == f) mouse = {};
  }
  void hide() {
    hidden = true;
    display->set_visible(false);
  }
  void show() {
    hidden = false;
    display->set_visible(true);
  }
};

// A source that only polls, and one that ends another source while it is polled.
struct counter_source {
  int polls = 0;
  crui::in_loop<counter_source> loop;
  explicit counter_source(crui::application& a) : loop(a, *this) {}
  void poll() { ++polls; }
};

struct ender {
  std::optional<counter_source>* victim;
  crui::in_loop<ender> loop;
  ender(crui::application& a, std::optional<counter_source>& v) : victim(&v), loop(a, *this) {}
  void poll() { victim->reset(); }
};

static_assert(crui::loop_source<fake_window> && crui::waiting_loop_source<fake_window>);
static_assert(crui::loop_source<counter_source> && !crui::waiting_loop_source<counter_source>);
static_assert(crui::pointer_feeder<fake_window> && crui::attached_panel<fake_window> && crui::hideable_panel<fake_window>);
static_assert(std::is_same_v<decltype(crui::pointer{std::declval<crui::display&>(), std::declval<fake_window&>()}), crui::pointer<16>>);

// A panel is attached only when it can be told both ends, and hidden only when it can also be shown.
struct only_attach {
  void attach(crui::display&) {}
};
struct only_detach {
  void detach(crui::display&) {}
};
struct only_hide {
  void hide() {}
};
struct only_show {
  void show() {}
};
static_assert(!crui::attached_panel<only_attach> && !crui::attached_panel<only_detach>);
static_assert(!crui::hideable_panel<only_hide> && !crui::hideable_panel<only_show>);

// A point starts at the top left corner, and two points are equal when both coordinates are.
static_assert(crui::point{} == crui::point{0, 0});
static_assert(!(crui::point{1, 2} == crui::point{1, 3}) && !(crui::point{1, 2} == crui::point{2, 2}));

int clicks = 0;
void clicked() { ++clicks; }

constexpr auto ui = crui::column({.size = {160 * px, 120 * px}})[
    crui::button({.id = "go", .ext_click_area = 4, .size = {80 * px, 40 * px}, .on_clicked = &clicked})[crui::label({.id = "text", .text = "Go"})]];

crui::point middle(crui::obj widget) {
  lv_area_t at;
  lv_obj_get_coords(widget.raw(), &at);
  return {(at.x1 + at.x2) / 2, (at.y1 + at.y2) / 2};
}

std::size_t heap_used(crui::application& app) { return app.heap().used; }

// run() polls the window, which feeds its pointer, and ends when the window is closed.
void run_until_closed(crui::application& app, fake_window& window, crui::obj button) {
  clicks = 0;
  const crui::point at = middle(button);
  window.events = {{fake_window::event::press, at}, {fake_window::event::release, at}, {fake_window::event::close, at}};
  const int polls = window.polls;
  check(app.run() == 0);
  check(clicks == 1 && window.polls == polls + 1 && window.waits == 0);  // closed in the first poll
}

// A close request that the program takes instead: ignored, run() goes on; hidden, run()
// goes on and the display draws nothing.
void close_taken(crui::application& app, fake_window& window, crui::display& display) {
  window.on_close = close_action::ignore;
  window.events = {{fake_window::event::close, {}}};
  app.step();
  check(!window.hidden && display.visible());
  window.on_close = close_action::hide;
  window.events = {{fake_window::event::close, {}}};
  app.step();
  check(window.hidden && !display.visible());
  window.show();
  window.on_close = close_action::quit;
}

// A hidden display draws nothing; shown again, it draws its whole screen once.
void hidden_draws_nothing(crui::application& app, fake_window& window, crui::display& display, crui::view<"label"> text) {
  display.hide();  // the panel hides itself
  check(window.hidden && !display.visible());
  std::array<std::byte, sizeof(frame.memory)> before{};
  std::memcpy(before.data(), frame.memory, before.size());
  const int drawn = window.drawn;
  text.set({.text = "Changed"});
  for (int i = 0; i < 5; ++i) app.advance(40 * ms), app.step();
  check(window.drawn == drawn && std::memcmp(before.data(), frame.memory, before.size()) == 0);
  display.show();  // the panel shows itself
  check(!window.hidden && display.visible());
  app.advance(40 * ms), app.step();
  check(window.drawn > drawn && std::memcmp(before.data(), frame.memory, before.size()) != 0);
}

// The visible state is told to what follows it, without an allocation.
int told = 0;
void count_told(crui::detail::watch_node&) { ++told; }

// The heap says how many blocks are in use: one more for each block taken, and as many as before
// when it is given back, whatever the bytes in use say then.
void heap_counts_blocks(crui::application& app) {
  const crui::heap_use before = app.heap();
  check(before.blocks > 0 && before.used > 0);
  constexpr std::size_t some = 40;
  void* const one = lv_malloc(some);
  void* const two = lv_malloc(some);
  check(app.heap().blocks == before.blocks + 2 && app.heap().used > before.used);
  lv_free(one);
  check(app.heap().blocks == before.blocks + 1);
  lv_free(two);
  check(app.heap().blocks == before.blocks);
}

void visible_is_observable(crui::application& app, crui::display& display) {
  crui::detail::watch_node node;
  node.changed = &count_told;
  const std::size_t heap = heap_used(app);
  crui::detail::display_access::visible_watchers(display).append(node);
  display.set_visible(false);
  display.set_visible(false);  // no change, nobody is told
  display.set_visible(true);
  check(told == 2 && heap_used(app) == heap);
  crui::detail::watch_list::remove(node);
}

void nothing_drawn(crui::area) {}

// A display that ends takes its watchers of visible() out of its list.
void a_display_ends_its_watchers(crui::application& app) {
  static constinit crui::frame<32, 32> small;
  crui::detail::watch_node node;
  node.changed = &count_told;
  {
    crui::display plain{app, small, &nothing_drawn};
    crui::detail::display_access::visible_watchers(plain).append(node);
    check(node.linked());
  }
  check(!node.linked());
}

// A panel that is given the screen piece by piece is attached, hidden and shown as a whole one is.
struct band_window {
  crui::display* display = nullptr;
  int detached = 0;
  bool hidden = false;
  void operator()(crui::area, std::span<const std::byte>) {}
  void attach(crui::display& d) { display = &d; }
  void detach(crui::display&) { display = nullptr, ++detached; }
  void hide() { hidden = true, display->set_visible(false); }
  void show() { hidden = false, display->set_visible(true); }
};

void a_band_panel_is_attached(crui::application& app) {
  static constinit crui::band<32, 32, 8> strip;
  band_window window;
  {
    crui::display display{app, strip, window};
    check(window.display == &display);
    display.hide();
    check(window.hidden && !display.visible());
    display.show();
    check(!window.hidden && display.visible());
  }
  check(window.display == nullptr && window.detached == 1);
}

// A display whose panel is a function has no window to hide: the request changes only its
// own state.
void a_function_panel_only_stops_drawing(crui::application& app) {
  static constinit crui::frame<32, 32> small;
  crui::display plain{app, small, &nothing_drawn};
  plain.hide();
  check(!plain.visible());
  plain.show();
  check(plain.visible());
}

// display_of finds the CppReflectUI display a widget is on.
void display_of_a_widget(crui::display& display, crui::obj button) { check(&crui::display_of(button) == &display); }

// A widget that is none breaks the precondition of display_of, also while a display exists. Run as a test of its own.
int display_of_no_widget() {
  crui::application app;
  crui::display display{app, frame, &nothing_drawn};
  return crui::display_of(crui::obj{nullptr}).width();
}

// The first source that can wait waits; without one, the application's idle function does.
int idled = 0;
void idle(crui::duration) { ++idled; }

void the_wait(crui::application& app, fake_window& window) {
  std::optional<counter_source> other{std::in_place, app};
  ender stop{app, other};  // joined after `other`: polled after it, and ends it
  window.events = {{fake_window::event::close, {}}};
  const int waits = window.waits;
  check(app.run() == 0 && window.waits == waits && !other.has_value());
}

// A source that ends with its application leaves the loop and later ends without it.
void a_source_outlives_its_application() {
  std::optional<counter_source> survivor;
  {
    crui::application app;
    const std::size_t heap = app.heap().used;
    survivor.emplace(app);
    check(survivor->loop.joined() && app.heap().used == heap);  // joining allocates nothing
    app.step();
    check(survivor->polls == 1);
  }
  check(!survivor->loop.joined());
  survivor.reset();
}

// A task that belongs to a screen ends with it; mounting again runs exactly one.
constinit crui::state ticks{crui::counter{}};
crui::task<> tick() {
  for (;;) {
    co_await crui::sleep(100 * ms);
    ++ticks;
  }
}

void a_task_tied_to_its_root(crui::application& app, crui::display& display) {
  constexpr std::int32_t steps = 10;
  {
    auto root = crui::mount<ui>(display.screen());
    check(crui::spawn(tick(), root.root()));
    for (int i = 0; i < steps; ++i) app.advance(50 * ms), app.step();
    check(ticks.get().value > 0);
  }
  const std::int32_t after_unmount = ticks.get().value;
  for (int i = 0; i < steps; ++i) app.advance(50 * ms), app.step();
  check(ticks.get().value == after_unmount);  // the task ended with the tree
  auto root = crui::mount<ui>(display.screen());
  check(crui::spawn(tick(), root.root()));
  const std::int32_t start = ticks.get().value;
  for (int i = 0; i < steps; ++i) app.advance(50 * ms), app.step();  // 500 ms: five ticks of one task
  check(ticks.get().value - start == 5);
}

// A widget on a display made through the C API has no crui::display: display_of breaks its
// precondition. Run as a test of its own, which expects the violation.
int display_of_a_c_display() {
  crui::application app;
  lv_display_t* raw = lv_display_create(32, 32);
  lv_obj_t* label = lv_label_create(lv_display_get_screen_active(raw));
  return crui::display_of(crui::obj{label}).width();
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::strcmp(argv[1], "display_of_c_display") == 0) {
    std::printf("no contract violation: %d\n", display_of_a_c_display());
    return 0;
  }
  if (argc == 2 && std::strcmp(argv[1], "display_of_no_widget") == 0) {
    std::printf("no contract violation: %d\n", display_of_no_widget());
    return 0;
  }
  a_source_outlives_its_application();
  crui::application app{{.idle = &idle}};
  fake_window window{app};
  crui::display display{app, frame, window};
  crui::pointer mouse{display, window};
  check(window.display == &display && static_cast<bool>(window.mouse));
  {
    auto root = crui::mount<ui>(display.screen());
    if (!root) return 1;
    app.advance(40 * ms), app.step();
    run_until_closed(app, window, root->get<"go">());
    close_taken(app, window, display);
    hidden_draws_nothing(app, window, display, root->get<"text">());
    display_of_a_widget(display, root->get<"go">());
  }
  heap_counts_blocks(app);
  visible_is_observable(app, display);
  a_display_ends_its_watchers(app);
  a_band_panel_is_attached(app);
  a_function_panel_only_stops_drawing(app);
  the_wait(app, window);
  a_task_tied_to_its_root(app, display);
  check(idled == 0);  // the window waits, so the idle function never runs
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
