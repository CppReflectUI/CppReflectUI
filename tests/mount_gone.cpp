// A handler of the program may delete a tree while the tree is being mounted: a widget that
// passes its events on tells its parent of its new text, while its own properties are still
// being set. The mount then has not happened, nothing of the tree is touched afterwards, and the
// object can be mounted again. (LVGL itself does not survive a parent deleted from its
// child-created or child-changed event, so no tree can.)

#include <crui/crui.hpp>
#include <crui/list.hpp>

#include "check.hpp"

#include <cstddef>
#include <cstring>
#include <utility>
#include <vector>

namespace {

using namespace crui::units;

constinit lv_obj_t* to_delete = nullptr;  // what the handler deletes, once
constinit int after_the_first = 0;        // children that the handler lets pass before it does

// Writes over everything LVGL's heap has free. LVGL's own heap leaves a freed widget readable, so
// a build that went on with a deleted widget would get away with it: after this it does not.
void write_over_what_is_free() {
  constexpr std::size_t largest = std::size_t{1} << 23;
  constexpr int filler = 0xFF;
  std::vector<void*> blocks;
  for (std::size_t size = largest; size >= sizeof(void*); size /= 2) {
    while (void* block = lv_malloc(size)) {
      std::memset(block, filler, size);
      blocks.push_back(block);
    }
  }
  for (void* block : blocks) lv_free(block);
}

void delete_it() {
  if (to_delete == nullptr || after_the_first-- > 0) return;
  lv_obj_delete(std::exchange(to_delete, nullptr));
  write_over_what_is_free();
}

struct item {
  crui::counter id;
  const char* name;
};
constinit crui::list<item, 4> items;

// The root hears of the text of its text areas. Each sets its place after its text, and the list
// after them keeps run-time storage.
constexpr auto ui = crui::group(
    {.id = "root", .size = {200 * px, 200 * px}, .on_value_changed = &delete_it},
    crui::label({.text = "first"}),
    crui::textarea({.event_bubble = true, .ext_click_area = 24, .text = "second", .x = 10 * px, .y = 10 * px}),
    crui::group(crui::each(items, &item::id, crui::label({.text = crui::bind(&item::name)}))),
    crui::group({.event_bubble = true}, crui::textarea({.event_bubble = true, .ext_click_area = 24, .text = "inner", .x = 10 * px})),
    crui::label({.id = "last", .text = "last"}));

std::size_t free_bytes() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.free_size;
}

// The handler deletes the holder of the tree or, when `holder` is null, the root itself, after
// `passed` events have gone by.
void a_mount_may_lose_its_tree(crui::obj screen, bool the_holder, int passed, bool measured) {
  const std::size_t before = free_bytes();
  lv_obj_t* holder = lv_obj_create(screen.raw());
  crui::mounted<ui> page;
  after_the_first = passed;
  to_delete = the_holder ? holder : nullptr;
  if (!the_holder) {
    // The root does not exist yet: the handler finds it as the parent of the child it hears of.
    static constinit bool armed = false;
    armed = true;
    lv_obj_add_event_cb(
        holder,
        [](lv_event_t* e) {
          if (std::exchange(armed, false)) to_delete = static_cast<lv_obj_t*>(lv_event_get_param(e));
        },
        LV_EVENT_CHILD_CREATED, nullptr);
  }
  const auto mounted = page.mount(crui::obj{holder});
  check(to_delete == nullptr);
  check(!mounted.has_value() && !page.has_value() && page.error() == crui::mount_error::not_mounted);
  check(lv_mem_test() == LV_RESULT_OK);
  if (the_holder) holder = lv_obj_create(screen.raw());
  check(page.mount(crui::obj{holder}).has_value());  // the handler is spent: the same object mounts
  check(page.has_value() && lv_obj_get_child_count(page.get<"root">().raw()) == 5);
  page.unmount();
  lv_obj_delete(holder);
  if (measured) check(free_bytes() == before);
}

}  // namespace

int main() {
  crui::application app;
  constinit static crui::frame<240, 240> frame;
  crui::display display{app, frame};
  for (int i = 0; i < 3; ++i) check(items.push_back({i, "row"}).has_value());
  // The texts the root hears of before the handler deletes: the first text area's, or the
  // second one's, which lies one widget deeper.
  constexpr int events = 2;
  // The first round may allocate what LVGL keeps; the second leaves the heap as it found it.
  for (const bool measured : {false, true}) {
    for (int passed = 0; passed < events; ++passed) {
      a_mount_may_lose_its_tree(display.screen(), false, passed, measured);
      a_mount_may_lose_its_tree(display.screen(), true, passed, measured);
    }
  }
  items.clear();
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
