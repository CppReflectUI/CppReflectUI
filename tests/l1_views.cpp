#include <crui/crui.hpp>

#include "check.hpp"
#include "full_heap.hpp"

#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>

namespace {

using label_view = crui::view<"label">;
using namespace crui::units;

std::size_t free_bytes() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.free_size;
}

int stateless_calls = 0;
int pressed_events = 0;
int set_swipes = 0;
void count_pressed_event(crui::event e) { pressed_events += e.code() == LV_EVENT_PRESSED ? 1 : 0; }
void count_swipe(crui::swipe) { ++set_swipes; }

void properties(crui::obj screen) {
  auto l = screen.add<"label">().set<"text">("Speed");
  check(std::strcmp(l.get<"text">(), "Speed") == 0);
  static_assert(std::is_same_v<decltype(l), crui::view<"label">>);

  auto a = screen.add<"arc">().set<"range">(0, 240).set<"value">(120);
  check(a.get<"value">() == 120);
  check(a.get<"max_value">() == 240);

  // A property of obj, reached from a label.
  int tag = 7;
  l.set<"user_data">(&tag);
  check(l.get<"user_data">() == &tag);

  // Typed properties: units and strict integers.
  a.set({.rotation = 90 * deg, .value = 30});
  check(a.get<"value">() == 30);
  check(a.get<"rotation">() == 90 * deg);
  // Several properties by name, typed as in set({...}): range before value, as set({...}) applies them, whatever
  // the order they are written in.
  a.set<"value", "range", "rotation">(200, {0, 300}, 45 * deg);
  check(a.get<"max_value">() == 300 && a.get<"value">() == 200 && a.get<"rotation">() == 45 * deg);
    l.set({.text = "km/h", .width = 80 * px});
  check(std::strcmp(l.get<"text">(), "km/h") == 0);
  lv_obj_update_layout(l.raw());
  check(l.get<"width">() == 80);

  // A view is a pointer: copies compare equal and convert to obj.
  crui::obj as_obj = l;
  check(as_obj.raw() == l.raw());
  check(crui::view<"label">{l.raw()} == l);
  check(!crui::view<"label">{});
}

// An event is named after its code, in lower case. "delete" is a keyword, so that one is "gone".
static_assert(crui::detail::event_name("LV_EVENT_CLICKED") == "clicked");
static_assert(crui::detail::event_name("LV_EVENT_SIZE_CHANGED") == "size_changed");
static_assert(crui::detail::event_name("LV_EVENT_DELETE") == "gone");
static_assert(crui::detail::event_name("LV_EVENT_ALL").empty() && crui::detail::event_name("LV_OPA_COVER").empty());

void events(crui::obj screen) {
  auto b = screen.add<"button">();
  stateless_calls = 0;
  pressed_events = 0;

  b.on<LV_EVENT_CLICKED>([] { ++stateless_calls; });
  int captured_calls = 0;
  b.on<LV_EVENT_CLICKED>([&captured_calls](crui::event e) {
    if (e.code() == LV_EVENT_CLICKED && e.target<crui::view<"button">>()) ++captured_calls;
  });
  int other_calls = 0;
  b.on<LV_EVENT_PRESSED>([p = &other_calls] { ++*p; });

  lv_obj_send_event(b.raw(), LV_EVENT_CLICKED, nullptr);
  lv_obj_send_event(b.raw(), LV_EVENT_CLICKED, nullptr);
  check(stateless_calls == 2);
  check(captured_calls == 2);
  check(other_calls == 0);

  // A capture smaller than a pointer fits as well.
  static int small_calls = 0;
  small_calls = 0;
  b.on<LV_EVENT_PRESSED>([step = std::uint8_t{2}] { small_calls += step; });
  lv_obj_send_event(b.raw(), LV_EVENT_PRESSED, nullptr);
  check(other_calls == 1 && small_calls == 2);

  // A run-time set adds handlers too, of each kind; a property next to them still applies.
  stateless_calls = 0;
  set_swipes = 0;
  auto s = screen.add<"button">();
  s.set({.width = 50 * px, .on_clicked = [] { ++stateless_calls; }, .on_pressed = &count_pressed_event,
         .on_swiped = &count_swipe});
  lv_obj_send_event(s.raw(), LV_EVENT_CLICKED, nullptr);
  lv_obj_send_event(s.raw(), LV_EVENT_PRESSED, nullptr);
  lv_obj_update_layout(s.raw());  // C API
  check(stateless_calls == 1);
  check(pressed_events == 1);
  check(lv_obj_get_width(s.raw()) == 50);  // C API
  check(lv_obj_get_event_count(s.raw()) == 3 && set_swipes == 0);  // C API: one handler each
}

void weak_views(crui::obj screen) {
  auto box = screen.add<"obj">();
  crui::weak<label_view> w{box.add<"label">()};
  check(w && !w.expired());

  crui::weak<label_view> copy = w;
  crui::weak<label_view> moved = std::move(w);
  check(w.expired());
  check(copy && moved && copy.get() == moved.get());

  lv_obj_delete(box.raw());  // the parent deletes the label
  check(copy.expired() && moved.expired());
  check(!copy.get());
}

// Copy and move assignment of a weak view work whichever of the two comes first in
// memory, and onto the view itself.
void weak_views_assign(crui::obj screen) {
  const auto label = screen.add<"label">();
  for (int from : {1, 0}) {
    const int to = 1 - from;
    crui::weak<label_view> pair[2];
    pair[from] = crui::weak<label_view>{label};
    pair[to] = pair[from];
    check(pair[to].get() == label && pair[from].get() == label);
    pair[to] = crui::weak<label_view>{};
    pair[to] = std::move(pair[from]);
    check(pair[to].get() == label && pair[from].expired());
  }
  crui::weak<label_view> self{label};
  crui::weak<label_view>& same = self;
  self = same;
  check(self.get() == label);
  self = std::move(same);
  check(self.get() == label);
  lv_obj_delete(label.raw());
  check(self.expired());
}

void owned_views(crui::obj screen) {
  const auto count = [&] { return lv_obj_get_child_count(screen.raw()); };
  const auto before = count();

  {
    crui::owned<label_view> o{screen.add<"label">()};
    check(count() == before + 1);
    crui::owned<label_view> p = std::move(o);
    check(!o && p);
    check(count() == before + 1);
  }
  check(count() == before);

  // The parent deletes first: the owner must not delete again.
  {
    auto box = screen.add<"obj">();
    crui::owned<label_view> o{box.add<"label">()};
    lv_obj_delete(box.raw());
    check(!o);
  }
  check(count() == before);

  // release() hands the widget back to its parent.
  label_view kept;
  {
    crui::owned<label_view> o{screen.add<"label">()};
    kept = o.release();
    check(!o);
  }
  check(count() == before + 1);
  lv_obj_delete(kept.raw());

  crui::owned<label_view> a{screen.add<"label">()};
  a = crui::owned<label_view>{screen.add<"label">()};  // the first label is deleted
  check(count() == before + 1);
  a.reset();
  check(count() == before);

  // Move assignment takes the other owner's widget and deletes its own, whichever of
  // the two owners comes first in memory.
  crui::owned<label_view> pair[2];
  for (int from : {1, 0}) {
    const int to = 1 - from;
    const auto mine = screen.add<"label">();
    const auto theirs = screen.add<"label">();
    pair[to] = crui::owned<label_view>{mine};
    pair[from] = crui::owned<label_view>{theirs};
    pair[to] = std::move(pair[from]);
    check(count() == before + 1);
    check(pair[to].get() == theirs && !pair[from]);
    pair[to].reset();
  }
  check(count() == before);

  // Moving an owner onto itself keeps its widget.
  crui::owned<label_view> self{screen.add<"label">()};
  crui::owned<label_view>& same = self;
  self = std::move(same);
  check(self && count() == before + 1);
}

// An owner that LVGL has no memory to tie to its widget deletes the widget at once:
// a widget it cannot track would either stay on the screen for ever, or be deleted
// by its parent while the owner still holds it.
void an_owner_without_memory_deletes_its_widget(crui::obj screen) {
  const auto count = [&] { return lv_obj_get_child_count(screen.raw()); };
  const auto before = count();
  {
    const auto label = screen.add<"label">();
    full_heap heap{0};
    crui::owned<label_view> o{label};
    heap.release();
    check(!o);
    check(count() == before);
  }
  check(count() == before);
}

// Moving an owner while LVGL's heap is full keeps the widget owned.
void an_owner_moves_without_memory(crui::obj screen) {
  const auto count = [&] { return lv_obj_get_child_count(screen.raw()); };
  const auto before = count();
  {
    crui::owned<label_view> o{screen.add<"label">()};
    full_heap heap{0};
    crui::owned<label_view> p = std::move(o);
    crui::owned<label_view> q;
    q = std::move(p);
    heap.release();
    check(q && !p && !o);
    check(count() == before + 1);
  }
  check(count() == before);
}

constexpr auto one_label = crui::label({.text = "x"});

// Each run gives mount a little more of LVGL's heap. Whatever allocation fails, mount
// either owns the whole tree or reports the failure and leaves nothing behind.
void mount_owns_its_tree_or_leaves_nothing(crui::obj screen) {
  const auto count = [&] { return lv_obj_get_child_count(screen.raw()); };
  const auto before = count();
  constexpr std::size_t step = sizeof(void*);
  bool mounted = false;
  for (std::size_t room = 0; !mounted; room += step) {
    full_heap heap{room};
    auto m = crui::mount<one_label>(screen);
    heap.release();
    mounted = m.has_value();
    check(count() == before + (mounted ? 1 : 0));
    check(!mounted || m->root());
  }
  check(count() == before);
}

}  // namespace

int main() {
  lv_init();
  lv_display_create(320, 240);
  auto screen = crui::screen_active();

  // LVGL allocates some things once, on first use (for example the screen's child
  // list). So the first pass warms up, and the next passes must leave nothing behind.
  std::size_t free_after[3];
  for (auto& f : free_after) {
    auto root = screen.add<"obj">();
    properties(root);
    events(root);
    weak_views(root);
    weak_views_assign(root);
    owned_views(root);
    an_owner_without_memory_deletes_its_widget(root);
    an_owner_moves_without_memory(root);
    mount_owns_its_tree_or_leaves_nothing(root);
    lv_obj_delete(root.raw());
    f = free_bytes();
  }
  check(free_after[1] == free_after[0]);
  check(free_after[2] == free_after[0]);

  lv_deinit();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
