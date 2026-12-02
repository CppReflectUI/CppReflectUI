// The run-time storage of a tree: one object sized by the compiler from what each node
// kind declares, held inside the crui::mounted that owns the widgets. The object is built
// where the caller keeps it and never moves.
#include <crui/look.hpp>
#include <crui/crui.hpp>

#include "check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <type_traits>
#include <vector>

namespace {

constexpr char tokens_json[] = {
#embed "look_tokens.json"
    , 0};
constexpr auto tok = crui::tokens<tokens_json>;

}  // namespace

template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};

namespace {

// A node kind that keeps storage: it counts the storages alive, and writes where it was
// built into its storage. It adds no widget.
int alive = 0;
std::vector<const void*> built_at;

struct stamp {
  template <const auto& Tree, std::size_t... Path>
  struct storage {
    std::size_t depth = 0;
    std::array<std::size_t, 4> path{};
    storage() noexcept { ++alive; }
    ~storage() { --alive; }
  };

  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, crui::detail::build_state& st) {
    auto& s = crui::detail::storage_of<Tree, Path...>(st);
    s.depth = sizeof...(Path);
    s.path = {Path...};
    built_at.push_back(&s);
    return parent;
  }
};

// A kind of the same shape that keeps nothing.
struct plain_kind {
  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, crui::detail::build_state&) {
    return parent;
  }
};

const void* scope_at = nullptr;

// A kind that opens a scope: its child keeps its storage inside the kind's own storage,
// as an arm of crui::shown will.
template <class Child>
struct scope_kind {
  crui::detail::kids<Child> kids{};

  template <const auto& Tree, std::size_t... Path>
  struct storage {
    bool opened = false;
    crui::detail::storage_t<Tree, Path..., 0> inner{};
  };

  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, crui::detail::build_state& st) {
    auto& s = crui::detail::storage_of<Tree, Path...>(st);
    s.opened = true;
    scope_at = &s;
    void* own = st.storage;
    st.storage = &s.inner;
    crui::detail::build<Tree, Path..., 0>(parent, st);
    st.storage = own;
    return parent;
  }
};

// Kinds whose `storage` is not what crui::mounted can hold.
struct needs_an_argument {
  template <const auto& Tree, std::size_t... Path>
  struct storage {
    explicit storage(int) {}
  };
};
struct throws_at_the_end {
  template <const auto& Tree, std::size_t... Path>
  struct storage {
    ~storage() noexcept(false) {}
  };
};

}  // namespace

template <class Child>
inline constexpr bool crui::detail::is_structural<scope_kind<Child>> = true;
template <>
inline constexpr bool crui::detail::is_structural<stamp> = true;
template <>
inline constexpr bool crui::detail::is_structural<plain_kind> = true;

namespace {

using namespace crui::units;

constexpr auto ui = crui::column({.size = {320 * px, 240 * px}})[
    crui::label({.id = "title", .text = "Storage"}),
    stamp{},
    crui::row[crui::label({.text = "a"}), stamp{}],
    crui::row[crui::box[stamp{}]]];

constexpr auto without = crui::column[crui::label({.id = "title", .text = "Plain"}), plain_kind{}];

using crui::detail::storage_t;

// What a kind's storage must be.
static_assert(crui::detail::storage_kind<stamp, ui, 1>);
static_assert(!crui::detail::storage_kind<plain_kind, ui, 1>);
static_assert(!crui::detail::storage_kind<needs_an_argument, ui, 1>);
static_assert(!crui::detail::storage_kind<throws_at_the_end, ui, 1>);

constexpr auto inner_row = crui::row[crui::label({.text = "inner"}), stamp{}];
constexpr auto scoped = crui::column[scope_kind<std::remove_cvref_t<decltype(inner_row)>>{{inner_row}}];

// The scope's child keeps its storage inside the kind's.
static_assert(std::is_same_v<decltype(storage_t<scoped>{}.s0.inner.s1), stamp::storage<scoped, 0, 0, 1>>);

// The storage is made from the kinds: a member s<k> for each child k with storage below.
static_assert(crui::detail::any_storage<std::remove_cvref_t<decltype(ui)>>);
static_assert(!crui::detail::any_storage<std::remove_cvref_t<decltype(without)>>);
static_assert(std::is_empty_v<crui::detail::tree_storage<without>>);
static_assert(std::is_same_v<storage_t<ui, 1>, stamp::storage<ui, 1>>);
static_assert(std::is_same_v<decltype(storage_t<ui>{}.s1), stamp::storage<ui, 1>>);
static_assert(std::is_same_v<decltype(storage_t<ui>{}.s2.s1), stamp::storage<ui, 2, 1>>);
static_assert(std::is_same_v<decltype(storage_t<ui>{}.s3.s0.s0), stamp::storage<ui, 3, 0, 0>>);
static_assert(sizeof(storage_t<ui>) == 3 * sizeof(stamp::storage<ui, 1>));

// The object holds the storage, and its size is a constant: no heap, any placement.
static_assert(sizeof(crui::mounted<ui>) >= sizeof(storage_t<ui>) + sizeof(crui::mounted<without>));
static_assert(crui::storage_size<ui> == sizeof(crui::mounted<ui>));
static_assert(!std::is_move_constructible_v<crui::mounted<ui>> && !std::is_copy_constructible_v<crui::mounted<ui>>);
static_assert(std::is_same_v<decltype(crui::mount<ui>(crui::obj{})), crui::mounted<ui>>);

template <class T>
concept can_detach = requires(T& t) { t.detach(); };
static_assert(can_detach<crui::mounted<without>> && !can_detach<crui::mounted<ui>>);

std::size_t heap_used() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.total_size - m.free_size;
}

std::size_t heap_blocks() {
  lv_mem_monitor_t m;
  lv_mem_monitor(&m);
  return m.used_cnt;
}

// Whether `p` points into the object `m`.
template <class M>
bool inside(const void* p, const M& m) {
  const auto at = reinterpret_cast<std::uintptr_t>(p);
  const auto first = reinterpret_cast<std::uintptr_t>(&m);
  return at >= first && at < first + sizeof(M);
}

// Whether the stamps were built at different places.
bool all_apart() {
  for (std::size_t i = 0; i < built_at.size(); ++i)
    for (std::size_t j = 0; j < i; ++j)
      if (built_at[i] == built_at[j]) return false;
  return true;
}

// Every stamp of `m` was built inside it, each at its own place, with its own path.
template <class M>
bool built_inside(const M& m) {
  if (built_at.size() != 3 || !all_apart()) return false;
  for (const void* at : built_at)
    if (!inside(at, m)) return false;
  const auto& last = *static_cast<const stamp::storage<ui, 3, 0, 0>*>(built_at[2]);
  return last.depth == 3 && last.path == std::array<std::size_t, 4>{3, 0, 0, 0};
}

void mounts_in_place(crui::obj screen) {
  built_at.clear();
  {
    auto root = crui::mount<ui>(screen);
    check(static_cast<bool>(root) && alive == 3 && built_inside(root));
    check(root->get<"title">().get<"text">() != nullptr);
    check(lv_obj_get_event_count(root.root().raw()) == 1);  // the one handler of the tree
  }
  check(alive == 0);  // the storage ends with the widgets
}

// A kind that opens a scope hands its child its own storage.
void opens_a_scope(crui::obj screen) {
  built_at.clear();
  {
    auto root = crui::mount<scoped>(screen);
    check(static_cast<bool>(root) && alive == 1 && built_at.size() == 1 && inside(built_at[0], root));
    const auto& scope = *static_cast<const storage_t<scoped, 0>*>(scope_at);
    check(inside(scope_at, root) && scope.opened && inside(built_at[0], scope));
  }
  check(alive == 0);
}

// Whether `m` is not mounted, as an crui::mounted made empty is.
template <class M>
bool not_mounted(const M& m) {
  return !m && !m.has_value() && !m.root() && m.error() == crui::mount_error::not_mounted;
}

// The parent deletes the tree first, or C code deletes its root: the storage ends with
// the root, while the widgets still exist, the crui::mounted is not mounted any more, and
// it deletes nothing twice.
void ends_with_the_root(crui::obj screen) {
  {
    auto box = screen.add<"obj">();
    auto root = crui::mount<ui>(box);
    check(alive == 3);
    lv_obj_delete(box.raw());
    check(alive == 0 && not_mounted(root));
  }
  {
    auto root = crui::mount<ui>(screen);
    lv_obj_delete(root.root().raw());  // C API
    check(alive == 0 && not_mounted(root));
  }
  check(alive == 0);
}

// A global made empty and mounted later.
constinit crui::mounted<ui> page;

void a_global_page(crui::obj screen) {
  check(not_mounted(page));
  built_at.clear();
  const auto mounted = page.mount(screen);
  check(mounted.has_value() && page.has_value() && static_cast<bool>(page) && alive == 3 && built_inside(page));
}

// The heap of LVGL, in bytes and blocks.
struct heap_use {
  std::size_t bytes;
  std::size_t blocks;
  bool operator==(const heap_use&) const = default;
};

heap_use heap_now() { return {heap_used(), heap_blocks()}; }

// Unmounts `m` and mounts it again: whether the heap was `before` in between and `first`
// after, as after the first mount.
bool one_cycle(crui::mounted<ui>& m, crui::obj screen, heap_use before, heap_use first) {
  m.unmount();
  const bool ended = not_mounted(m) && alive == 0 && heap_now() == before;
  built_at.clear();
  const bool again = m.mount(screen).has_value() && built_inside(m) && heap_now() == first;
  return ended && again;
}

// unmount() ends the page; mount(parent) builds it again in the same memory, and the heap
// is what it was after the first mount, every time.
void unmount_and_mount_again(crui::obj screen) {
  constexpr int cycles = 100;
  static constinit crui::mounted<ui> cycled;
  const heap_use before = heap_now();
  check(cycled.mount(screen).has_value());
  const heap_use first = heap_now();
  bool stable = true;
  for (int i = 0; i < cycles; ++i) stable = one_cycle(cycled, screen, before, first) && stable;
  check(stable && alive == 3);
  std::printf("mount: %zu bytes in %zu blocks; the same after %d cycles of unmount and mount\n",
              first.bytes - before.bytes, first.blocks - before.blocks, cycles);
  cycled.unmount();
}

// The parent deletes the page: it can be mounted again, under another parent.
void mount_after_the_parent_went(crui::obj screen) {
  static constinit crui::mounted<ui> orphan;
  auto box = screen.add<"obj">();
  check(orphan.mount(box).has_value());
  lv_obj_delete(box.raw());
  check(not_mounted(orphan) && alive == 0);
  built_at.clear();
  check(orphan.mount(screen).has_value() && built_inside(orphan) && alive == 3);
  orphan.unmount();
  check(not_mounted(orphan) && alive == 0);
}

// In memory of the caller's, with placement new behind a name.
void in_caller_memory(crui::obj screen) {
  alignas(crui::mounted<ui>) std::array<std::byte, crui::storage_size<ui>> memory;
  const auto children = lv_obj_get_child_count(screen.raw());
  built_at.clear();
  auto& root = crui::mount_in<ui>(memory, screen);
  check(static_cast<void*>(&root) == memory.data() && static_cast<bool>(root) && alive == 3 && built_inside(root));
  std::destroy_at(&root);
  check(alive == 0 && lv_obj_get_child_count(screen.raw()) == children);
}

// Memory that is larger than the tree needs is fine: the tree is built at its start.
void in_larger_caller_memory(crui::obj screen) {
  alignas(crui::mounted<ui>) std::array<std::byte, crui::storage_size<ui> + 16> memory;
  built_at.clear();
  auto& root = crui::mount_in<ui>(memory, screen);
  check(static_cast<void*>(&root) == memory.data() && static_cast<bool>(root) && alive == 3);
  std::destroy_at(&root);
  check(alive == 0);
}

// Code that keeps an crui::mounted keeps the prvalue: a returned call, a member, an
// optional. Each is built in its final place.
crui::mounted<ui> make(crui::obj parent) { return crui::mount<ui>(parent); }

struct two_screens {
  crui::mounted<ui> first;
  crui::mounted<ui> second;
};

void kept_where_built(crui::obj screen) {
  {
    built_at.clear();
    auto returned = make(screen);
    check(built_inside(returned));
  }
  {
    two_screens s{crui::mount<ui>(screen), crui::mount<ui>(screen)};
    check(alive == 6 && static_cast<bool>(s.first) && static_cast<bool>(s.second));
  }
  {
    std::optional<crui::mounted<ui>> later;
    built_at.clear();
    later.emplace(screen);
    check(later.has_value() && built_inside(*later));
    later.reset();
    check(alive == 0);
  }
  check(alive == 0);
}

// A tree that keeps nothing costs what it cost: the widgets and one handler. detach()
// and crui::place work for it as before.
void a_tree_without_storage(crui::obj screen) {
  crui::obj root;
  {
    auto m = crui::mount<without>(screen);
    root = m.detach();
    check(root && !m.root());
  }
  check(lv_obj_is_valid(root.raw()));
  lv_obj_delete(root.raw());
  const auto placed = crui::place<without>(screen);
  check(placed && lv_obj_get_event_count(placed.raw()) == 0);
  lv_obj_delete(placed.raw());
}

// The step by which the free heap grows from one round to the next.
constexpr std::size_t heap_step = 8;

// One block of at most `size` bytes, or null: the block's own header may not fit.
void* take_block(std::size_t size) {
  void* p = nullptr;
  while (p == nullptr && size >= heap_step) {
    p = lv_malloc(size);
    if (p == nullptr) size -= size / 16 > heap_step ? size / 16 : heap_step;
  }
  return p;
}

// Takes LVGL's heap until only `budget` bytes are free.
std::vector<void*> take_heap_but(std::size_t budget) {
  std::vector<void*> taken;
  for (;;) {
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    if (m.free_size <= budget || m.free_biggest_size == 0) return taken;
    void* p = take_block(m.free_biggest_size > budget ? m.free_biggest_size - budget : m.free_biggest_size);
    if (p == nullptr) return taken;
    taken.push_back(p);
  }
}

// Mounts `again` once, again after each failure; a failure must leave no storage and no
// widget. Whether it succeeded: then it is unmounted at once.
template <const auto& Tree>
bool mount_once(crui::mounted<Tree>& again, crui::obj screen, std::size_t children) {
  if (again.mount(screen)) {
    again.unmount();
    return true;
  }
  check(!again && again.error() == crui::mount_error::out_of_memory && alive == 0 &&
        lv_obj_get_child_count(screen.raw()) == children);
  return false;
}

// Rounds of the heap running out, each with a little more room, before the mount must succeed.
// The guard of a style add needs room for the longest list of styles LVGL allows
// (crui::detail::style_list_bound), so a tree with styles needs more rounds than one without.
constexpr int most_rounds = 4000;

// The heap runs out at every point of the mount of Tree: nothing is left behind, neither storage
// nor widgets nor heap. LVGL's theme is off: it crashes when its own realloc fails.
template <const auto& Tree>
void out_of_memory_leaves_nothing(crui::obj screen) {
  const std::size_t children = lv_obj_get_child_count(screen.raw());
  const std::size_t start = heap_used();
  const std::size_t start_blocks = heap_blocks();
  lv_log_register_print_cb([](lv_log_level_t, const char*) {});  // a thousand expected failures
  static constinit crui::mounted<Tree> page_again;  // one object, mounted again after each failure
  int failed = 0;
  bool mounted = false;
  for (int round = 0; round < most_rounds && !mounted; ++round) {
    const std::vector<void*> taken = take_heap_but(static_cast<std::size_t>(round) * heap_step);
    mounted = mount_once(page_again, screen, children);
    failed += mounted ? 0 : 1;
    for (void* p : taken) lv_free(p);
    // Counted in blocks: the allocator may keep a few bytes of a split block for a while.
    check(alive == 0 && heap_blocks() == start_blocks);
  }
  lv_log_register_print_cb(nullptr);
  check(mounted && failed > 0 && heap_used() == start);
  std::printf("out of memory at %d points\n", failed);
}

// A tree whose widgets add styles: the start of a group and of a row, a node's own style, and a
// look with a layer. Each add can find the heap empty.
constexpr auto styled = crui::group[crui::row({.style = {.pad_left = tok.flat.pad_all}})[
    crui::box({.style = crui::look<"padded">}), stamp{}]];

// A call that breaks a contract ends the program with a contract violation. Each case is
// run as a test of its own, which expects that.
struct violation {
  const char* name;
  int (*run)(crui::obj screen);
};

constinit crui::mounted<ui> misused;

constexpr violation violations[] = {
    {"unmount_not_mounted", [](crui::obj) { return misused.unmount(), 0; }},
    {"mount_twice",
     [](crui::obj screen) {
       static_cast<void>(misused.mount(screen));
       return misused.mount(screen).has_value() ? 1 : 0;
     }},
    {"get_not_mounted", [](crui::obj) { return misused.get<"title">().raw() == nullptr ? 0 : 1; }},
    {"mount_in_too_small",
     [](crui::obj screen) {
       alignas(crui::mounted<ui>) static std::array<std::byte, crui::storage_size<ui>> memory;
       return &crui::mount_in<ui>(std::span<std::byte>(memory).first(memory.size() - 1), screen) == nullptr ? 0 : 1;
     }},
    {"mount_in_misaligned",
     [](crui::obj screen) {
       alignas(crui::mounted<ui>) static std::array<std::byte, crui::storage_size<ui> + alignof(crui::mounted<ui>)> memory;
       return &crui::mount_in<ui>(std::span<std::byte>(memory).subspan(1), screen) == nullptr ? 0 : 1;
     }},
    {"unmount_after_parent",
     [](crui::obj screen) {
       auto box = screen.add<"obj">();
       static_cast<void>(misused.mount(box));
       lv_obj_delete(box.raw());
       return misused.unmount(), 0;
     }},
};

int violates(const char* which, crui::obj screen) {
  for (const violation& v : violations)
    if (std::strcmp(which, v.name) == 0) return v.run(screen);
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  lv_init();
  lv_display_t* display = lv_test_display_create(320, 240);
  lv_display_set_theme(display, nullptr);
  auto screen = crui::screen_active();

  if (argc == 2) {
    std::printf("no contract violation: %d\n", violates(argv[1], screen));
    return 0;
  }

  mounts_in_place(screen);
  opens_a_scope(screen);
  ends_with_the_root(screen);
  in_caller_memory(screen);
  in_larger_caller_memory(screen);
  kept_where_built(screen);
  a_tree_without_storage(screen);
  unmount_and_mount_again(screen);
  mount_after_the_parent_went(screen);
  out_of_memory_leaves_nothing<ui>(screen);
  out_of_memory_leaves_nothing<styled>(screen);
  a_global_page(screen);  // last: the global outlives LVGL

  lv_deinit();
  check(alive == 0);  // LVGL deleted the page's widgets, and with them its storage
  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
