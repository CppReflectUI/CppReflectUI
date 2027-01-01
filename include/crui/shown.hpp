#pragma once

// crui::shown: a node that follows a state of an enum or a bool, and shows the tree of its value.
//
//   enum class page { home, settings, ink };
//   constinit crui::state<page> current{page::home};
//
//   constexpr auto window = crui::group({.size = {480 * px, 320 * px}})[
//       crui::shown(current)[
//           crui::is<page::home>(home_ui, {.on_shown = &start_home}),
//           crui::is<page::settings, page::ink>(settings_ui),  // one tree for two values: kept between them
//           crui::otherwise()]];                                // nothing for the other values
//
//   constexpr auto banner = crui::group()[crui::when(online)[online_ui]];  // a bool: the tree, or nothing
//
// The rules:
//
//   - An arm is crui::is<values...>(tree), crui::is<values...>() for nothing, or a last
//     crui::otherwise(tree) or crui::otherwise(). Every value has exactly one arm, as in crui::match.
//   - A tree of an arm is a constexpr variable of its own. Its ids are its own: a function
//     given to .on_shown gets a crui::held<tree> after the tree is built, and reaches them there.
//   - crui::shown is the only child of its widget.
//   - The old tree is deleted before the new one is built: the heap holds one page at a time.
//   - A change of the state is shown at the start of the display's next refresh, so several
//     changes in one handler build one tree, and code after `current = page::ink;` still sees
//     the old widgets. crui::settle() shows it at once.
//   - The trees live in the storage of the tree that holds crui::shown, inside its crui::mounted:
//     one region of the size of the largest. CppReflectUI allocates nothing for a switch.
//   - If a widget of the old tree had the focus, the first widget of the new tree that is not hidden
//     gets it.

#include <crui/detail/missing.hpp>
#include <crui/animate.hpp>
#include <crui/computed.hpp>
#include <crui/detail/focus.hpp>
#include <crui/detail/moving_pages.hpp>
#include <crui/easing.hpp>
#include <crui/detail/deferred.hpp>
#include <crui/detail/enumerators.hpp>
#include <crui/detail/page_memory.hpp>
#include <crui/detail/page_sizes.hpp>
#include <crui/detail/watch.hpp>
#include <crui/display.hpp>
#include <crui/match.hpp>
#include <crui/one_of.hpp>
#include <crui/state.hpp>
#include <crui/tree.hpp>

#include <lvgl/lvgl.h>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstdint>
#include <memory>
#include <new>
#include <span>
#include <cstddef>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/shown.hpp"> = true;
}  // namespace crui::detail

namespace crui {

namespace detail {

// ---- the arms ----------------------------------------------------------------------

// The handle that a function of .on_shown takes: crui::held<T> of void (*)(crui::held<T>).
template <class F>
struct on_shown_handle;
template <class H>
struct on_shown_handle<void (*)(H)> {
  using type = H;
};

template <auto F>
void call_on_shown(const void* handle) {
  F(*static_cast<const typename on_shown_handle<decltype(F)>::type*>(handle));
}

// What .on_shown keeps of a function void f(crui::held<T>): a call that takes the handle, and
// the tree T, to check it against the arm.
struct shown_hook {
  void (*call)(const void* handle) = nullptr;
  const void* tree = nullptr;

  constexpr shown_hook() = default;

  template <const auto& T>
  consteval shown_hook(void (*f)(held<T>))
      : call(std::meta::extract<void (*)(const void*)>(
            std::meta::substitute(^^call_on_shown, {std::meta::reflect_constant(f)}))),
        tree(&T) {}

  // Any other function: the same signature without the constraint, to say what is wanted.
  template <class F>
  shown_hook(F) = delete("crui::shown: .on_shown and .on_front take a function void f(crui::held<tree>), "
                         "where tree is the tree of the arm.");
};

// How a page enters or leaves: one property of its root, from one value to another.
struct transition_spec {
  lv_anim_exec_xcb_t step = nullptr;  // null: none
  std::int32_t from = 0;
  std::int32_t to = 0;
  std::uint32_t ms = 0;
  easing how{};
  unsigned char axis = 0;  // 1: it moves the page along x, 2: along y, 0: it changes something else
};

// The hooks of a page of another file: crui::page_of<ui, {.on_shown = &start, .on_front = &look}>.
// A template argument must be structural, which a transition is not, so an arm's options hold the
// same two members and its transitions.
struct page_options {
  shown_hook on_shown;
  shown_hook on_front;
  void (*on_left)() = nullptr;
};

// What an arm takes beside its tree: crui::is<page::home>(home_ui, {.on_shown = &start, .on_front = &look}).
struct arm_options {
  // Called after the tree is built, with a handle to it: its ids, a task tied to its root.
  shown_hook on_shown;
  // Called each time the page comes to the front: when it was just built, after .on_shown, and
  // when a page that was still built comes back.
  shown_hook on_front;
  // Called when the screen leaves the history of a crui::navigator (crui/navigator.hpp), not when another
  // one lies over it. It takes no handle: a screen under another one has no widgets.
  void (*on_left)() = nullptr;
  // The gesture that goes back in a crui::navigator does nothing while this screen is the current one: the
  // screen is left another way. The strip still takes the press, and nav.back() still goes back.
  bool no_back_swipe = false;
  // How this page comes in and goes, in place of the ones of crui::shown: a page that comes from
  // the top while the others slide sideways. Left out, the page takes the transitions of
  // crui::shown. The ones for a change back are .enter and .leave when left out here.
  transition_spec enter{};
  transition_spec leave{};
  transition_spec enter_back{};
  transition_spec leave_back{};
};

// An arm: the pattern of crui::match, and the tree it shows (none for T = void).
template <class Pattern, class T>
  requires included<"crui/shown.hpp">
struct tree_arm<Pattern, T> {
  const T* tree;
  arm_options options;
};

template <class A>
inline constexpr bool arm_shows_tree = false;
template <class Pattern, class T>
inline constexpr bool arm_shows_tree<tree_arm<Pattern, T>> = !std::is_void_v<T>;

template <class A>
inline constexpr bool is_tree_arm = false;
template <class Pattern, class T>
inline constexpr bool is_tree_arm<tree_arm<Pattern, T>> = true;

template <class A>
struct tree_arm_pattern;
template <class Pattern, class T>
struct tree_arm_pattern<tree_arm<Pattern, T>> {
  using type = Pattern;
};

// ---- the checks of the arms ----------------------------------------------------------

template <class E, auto... Values>
consteval void add_arm_values(std::vector<E>& out, std::type_identity<one_of<Values...>>) {
  (out.push_back(static_cast<E>(Values)), ...);
}
template <class E>
consteval void add_arm_values(std::vector<E>&, std::type_identity<anything>) {}

template <class E, auto... Values>
consteval std::string_view arm_type_problem(std::type_identity<one_of<Values...>>) {
  std::string_view problem;
  ((problem.empty() && !value_of_subject<E, Values>
        ? problem = std::define_static_string(
              "crui::shown follows a state of " + str(std::meta::display_string_of(^^E)) +
              ", and an arm names a value of " + str(std::meta::display_string_of(^^decltype(Values))) +
              ". Name a value of the state's type: crui::is<" + str(std::meta::display_string_of(^^E)) + "::...>.")
        : problem),
   ...);
  return problem;
}
template <class E>
consteval std::string_view arm_type_problem(std::type_identity<anything>) {
  return {};
}

template <class Pattern>
inline constexpr bool is_otherwise = std::same_as<Pattern, anything>;

// Where the arms stand, as an error, or nothing.
template <class... A>
consteval std::string_view arm_order_problem() {
  if (sizeof...(A) == 0) return "crui::shown needs an arm for each value: crui::shown(state, crui::is<value>(tree), ...).";
  if ((int{is_otherwise<typename tree_arm_pattern<A>::type>} + ...) > 1) return "crui::shown has more than one crui::otherwise arm.";
  if ((is_otherwise<typename tree_arm_pattern<A>::type> || ...) &&
      !is_otherwise<typename tree_arm_pattern<A...[sizeof...(A) - 1]>::type>)
    return "crui::shown: crui::otherwise must be the last arm; the arms after it can never be shown.";
  return {};
}

// The first value that two arms name, as an error, or nothing.
template <class E>
consteval std::string_view duplicate_arm_problem(const std::vector<E>& covered) {
  for (std::size_t i = 0; i < covered.size(); ++i)
    for (std::size_t j = i + 1; j < covered.size(); ++j)
      if (covered[i] == covered[j])
        return std::define_static_string("crui::shown has two arms for " + value_text(covered[i]) +
                                         ". Each value needs one; one arm may name several: crui::is<a, b>(tree).");
  return {};
}

// What is wrong with how the arms cover the values of E, or nothing.
template <class E>
consteval std::string_view arm_coverage_problem(const std::vector<E>& covered, bool wildcard) {
  if (const auto p = duplicate_arm_problem(covered); !p.empty()) return p;
  const auto missing = missing_values(covered);
  if (!wildcard && !missing.empty())
    return std::define_static_string("crui::shown does not cover: " + missing +
                                     ". Add an arm for each; crui::is<value>() shows nothing for it.");
  if (wildcard && missing.empty())
    return "crui::shown already covers every value, so its crui::otherwise arm can never be shown. Remove it.";
  return {};
}

// What is wrong with the arms A of a node that follows a value of E, or nothing.
template <class E, class... A>
consteval std::string_view shown_problem() {
  if constexpr (!(is_tree_arm<A> && ...)) {
    return "crui::shown takes arms: crui::is<value>(tree), crui::is<value>() for nothing, and a last "
           "crui::otherwise(tree). A tree is a constexpr variable: constexpr auto home = crui::column(...);";
  } else {
    if (const auto p = arm_order_problem<A...>(); !p.empty()) return p;
    std::string_view wrong;
    ((wrong = wrong.empty() ? arm_type_problem<E>(std::type_identity<typename tree_arm_pattern<A>::type>{}) : wrong), ...);
    if (!wrong.empty()) return wrong;
    std::vector<E> covered;
    (add_arm_values(covered, std::type_identity<typename tree_arm_pattern<A>::type>{}), ...);
    return arm_coverage_problem(covered, (is_otherwise<typename tree_arm_pattern<A>::type> || ...));
  }
}

// Whether S is a crui::navigator, which crui/navigator.hpp shows with functions of its own.
template <class S>
inline constexpr bool is_navigator = false;

// A state or a computed that crui::shown follows: of an enum or a bool.
template <class S>
concept shown_source = dependency<S> && !is_navigator<S> && (std::is_enum_v<value_of<S>> || std::same_as<value_of<S>, bool>);

// ---- the focus -----------------------------------------------------------------------

// Whether `o` lies below `holder`.
inline bool lies_below(const lv_obj_t* o, const lv_obj_t* holder) {
  for (const lv_obj_t* p = o != nullptr ? lv_obj_get_parent(o) : nullptr; p != nullptr; p = lv_obj_get_parent(p))
    if (p == holder) return true;
  return false;
}

// The group whose focused widget lies below `holder`, or null.
inline lv_group_t* focus_below(const lv_obj_t* holder) {
  lv_group_t* g = lv_group_get_default();
  return g != nullptr && lies_below(lv_group_get_focused(g), holder) ? g : nullptr;
}

// Focuses the first widget of `g` below `root`, the root of a new tree, that is not hidden. The tree is shown
// from its top, so the focus scrolls nothing.
inline void focus_first(lv_group_t* g, lv_obj_t* root) {
  const std::uint32_t count = lv_group_get_obj_count(g);
  for (std::uint32_t i = 0; i < count; ++i) {
    lv_obj_t* o = lv_group_get_obj_by_index(g, i);
    if ((o == root || lies_below(o, root)) && !is_out_of_sight(o)) {
      const bool scrolls = lv_obj_is_scroll_on_focus(o);
      lv_obj_set_scroll_on_focus(o, false);
      lv_group_focus_obj(o);
      lv_obj_set_scroll_on_focus(o, scrolls);
      return;
    }
  }
}

// ---- pages from other files ----------------------------------------------------------

inline constexpr std::size_t no_arm = static_cast<std::size_t>(-1);

struct shown_slot;

}  // namespace detail

// A page whose tree is in a file of its own: what crui::page_of<ui> gives. The file of the page
// defines it, and every other file declares it:
//
//   // pages.hpp
//   extern const crui::page home_page;
//   // home_page.cpp
//   constinit const crui::page home_page = crui::page_of<ui>;  // or crui::page_of<ui, {.on_shown = &start_home}>
//   // shell.cpp
//   crui::shown(current)[crui::is<page::home>(home_page), ...]
//
// It is constant data: the size and alignment of the page's crui::mounted, and the functions that
// build and end it in memory that crui::shown gives. No code of the page runs before it is shown.
struct page {
  std::size_t size;
  std::size_t align;
  std::size_t block;  // the bytes of its block with CPPREFLECTUI_PAGE_MEMORY (detail/page_memory.hpp), else 0
  const void* identity;                            // one address for each tree: what a handle checks
  bool (*mount)(void* memory, lv_obj_t* parent);  // false: LVGL had no memory; nothing is alive
  void (*end)(void* memory);                      // deletes its widgets
  void (*abandon)(void* memory);                  // leaves its widgets to LVGL, which deletes them next
  lv_obj_t* (*root)(const void* memory);
  void (*on_shown)(detail::shown_slot& slot);     // after it is built, or null
  void (*on_front)(detail::shown_slot& slot);     // each time it comes to the front, or null
  void (*on_left)();                              // when its screen leaves the history of a crui::navigator, or null
};

namespace detail {

// Whether an arm shows a page of another file.
template <class A>
inline constexpr bool arm_shows_page = false;
template <class Pattern>
inline constexpr bool arm_shows_page<tree_arm<Pattern, page>> = true;

// One place for a page: its memory, which page is there, and what it is doing.
// A kept page is built and hidden: it was shown, and may come back without being built again.
enum class slot_phase : unsigned char { empty, shown, entering, leaving, kept };

struct shown_core;

struct shown_slot {
  std::byte* memory = nullptr;
  std::byte* taken = nullptr;   // with page memory and pages of other files: its memory, from the shared pool
  const page* holds = nullptr;  // null: empty
  std::size_t arm = no_arm;
  slot_phase phase = slot_phase::empty;
  shown_core* owner = nullptr;
  lv_anim_exec_xcb_t moving = nullptr;  // the setter that a transition of the page runs
  std::int32_t at = 0;                 // where that transition stands
  std::int32_t rest = 0;               // where that setter puts the page when it is at rest
  std::uint32_t in_front_at = 0;       // when it was last at the front: the kept page shown longest ago goes first
  unsigned char axis = 0;              // the axis of that transition: transition_spec::axis
};

// What a page is known by: one byte for each tree. A page that kept the address of its tree made the linker store the
// whole tree, most of it empty slots.
template <const auto& Tree>
inline constexpr char page_identity{};

// A picture of a page, in the room of its display, while the pages slide as pictures.
struct taken_picture {
  const shown_slot* of = nullptr;  // null: free
  std::int32_t width = 0;
  std::int32_t height = 0;
  std::int32_t margin = 0;  // what the picture has around the page on each side
  std::size_t stride = 0;
};

// What shows the pictures before the next frame, once for all the pages that moved.
struct picture_painter : deferred_node {
  shown_core* core = nullptr;
};

// `InTree`: the page belongs to the tree that shows it, whose check of the text holds for it.
template <const auto& Tree, bool InTree>
bool page_mount(void* memory, lv_obj_t* parent) {
  mounted<Tree>* tree = nullptr;
  if constexpr (InTree) tree = mounted_access::build_page<Tree>(memory, obj{parent});
  else tree = ::new (memory) mounted<Tree>(obj{parent});
  if (tree->has_value()) return true;
  std::destroy_at(tree);
  return false;
}

template <const auto& Tree>
void page_end(void* memory) {
  std::destroy_at(static_cast<mounted<Tree>*>(memory));
}

template <const auto& Tree>
void page_abandon(void* memory) {
  auto& tree = *static_cast<mounted<Tree>*>(memory);
  mounted_access::abandon(tree);
  std::destroy_at(&tree);
}

template <const auto& Tree>
lv_obj_t* page_root(const void* memory) {
  return static_cast<const mounted<Tree>*>(memory)->root().raw();
}

// The tree in `slot`, if it is Tree and alive: what a handle asks at each use.
template <const auto& Tree>
mounted<Tree>* page_find(void* slot) {
  auto& s = *static_cast<shown_slot*>(slot);
  if (s.holds == nullptr || s.holds->identity != &page_identity<Tree>) return nullptr;
  auto* tree = reinterpret_cast<mounted<Tree>*>(s.memory);
  return tree->has_value() ? tree : nullptr;
}

// Calls the hook H (.on_shown or .on_front) of Hooks with a handle to the page in `slot`.
template <const auto& Tree, page_options Hooks, std::meta::info H>
void page_call(shown_slot& slot) {
  const auto handle = held_access::make<Tree>(&slot, &page_find<Tree>);
  Hooks.[:H:].call(&handle);
}

// The function of a page that calls hook H of Hooks, or null.
template <const auto& Tree, page_options Hooks, std::meta::info H>
consteval void (*page_hook_of())(shown_slot&) {
  if constexpr (is_null(Hooks.[:H:].tree)) {
    return nullptr;
  } else {
    if (std::meta::reflect_constant(Hooks.[:H:].tree) != std::meta::reflect_constant(static_cast<const void*>(&Tree)))
      fail("crui::page_of<ui, {.on_shown = ..., .on_front = ...}>: the function of ." +
           str(std::meta::identifier_of(H)) + " takes the crui::held of another tree than the page's. Write void f(crui::held<" +
           str(std::meta::display_string_of(std::meta::reflect_object(Tree))) + ">).");
    return &page_call<Tree, Hooks, H>;
  }
}

// The block of a page with CPPREFLECTUI_PAGE_MEMORY: what LVGL allocates while the page is built, summed
// from its tree. For each widget LVGL's struct and its list of children and events, and an allowance for
// what hangs on it; for each property set, an allowance for the styles, handlers and watchers it brings; for
// each style of a part or a state, LVGL's entry for it; for each text, its copy.
// The allowances are in pointers, so that they follow the target. Fitted to the peaks of the watch's
// pages, 64-bit (2026-12-24): the sum is 1.05 to 1.41 times each page's peak on v9.6.1 and 1.09 to 1.48
// times on the v10 pin. tests/watch_page_memory.cpp holds every page between its peak and one and a half
// times it. A page that needs more spills into the shared pool, which is slower to give back and counted,
// never wrong.
// A part of each allowance is in bytes: what hangs on a widget is not all pointers (LVGL's event and style
// entries hold 32-bit numbers too), so an allowance in pointers alone halves on a 32-bit target while the need
// does not. On the ESP32-S3 (2026-12-26, the watch's 22 screens) the home page's block was 4 bytes short and
// the fullest block stood at 95 percent of its size; with the bytes each has room. On a 64-bit target the
// two parts add up to what the allowance was.
inline constexpr std::size_t page_pointers_of_a_widget = 10;
inline constexpr std::size_t page_bytes_of_a_widget = 16;
inline constexpr std::size_t page_pointers_of_a_property = 8;
inline constexpr std::size_t page_pointers_of_a_layer = 3;  // a style for a part or a state: LVGL's entry in the widget's list
inline constexpr std::size_t page_pointers_of_a_structure = 36;  // crui::each and its like: a view, its watchers and handlers
inline constexpr std::size_t page_bytes_of_a_structure = 32;

// The characters of a text that follows a state, its zero included: LVGL copies it as it does a constant one,
// and only the program knows how long it gets.
inline constexpr std::size_t page_characters_of_a_followed_text = 32;

// The bytes LVGL takes to copy a constant text; 0 for a value that is no text, or that follows a state.
template <class A>
consteval std::size_t copied_bytes(const A& a) {
  if constexpr (requires { static_cast<const char*>(a.v.v0); })
    if (a.set) {
      const char* text = static_cast<const char*>(a.v.v0);
      if (text != nullptr) return page_block_bytes(std::string_view{text}.size() + 1);
    }
  return 0;
}

// The same for the text of a widget, which may follow a state.
template <class A>
consteval std::size_t text_bytes(const A& a) {
  if (a.set && a.follows != 0) return page_block_bytes(page_characters_of_a_followed_text);
  return copied_bytes(a);
}

// The styles for a part or a state that a widget's own style and its look bring.
template <class N>
consteval std::size_t layer_bytes(const N& n) {
  return n.p.style.has ? n.p.style.value.layers.count * page_pointers_of_a_layer * sizeof(void*) : 0;
}

// The texts that LVGL copies for a widget: its text, and a dropdown's or a roller's options.
template <class N>
consteval std::size_t copied_text_bytes(const N& n) {
  std::size_t bytes = 0;
  if constexpr (requires { n.p.text; }) bytes += text_bytes(n.p.text);
  if constexpr (requires { n.p.options; }) bytes += copied_bytes(n.p.options);
  return bytes;
}

// A structural node, such as crui::each or a crui::shown inside a page: its own few allocations. Its
// rows and pages are not in this block: they are counted by the data, or have blocks of their own.
template <class S>
  requires is_structural<S>
consteval std::size_t page_block_of(const S&) {
  return page_pointers_of_a_structure * sizeof(void*) + page_bytes_of_a_structure;
}

// The size of LVGL's struct of `widget`, from a list of them.
consteval std::size_t struct_bytes_of(std::span<const widget_size> list, std::string_view widget) {
  for (const widget_size& w : list)
    if (w.name == widget && w.bytes != 0) return w.bytes;
  fail("CPPREFLECTUI_PAGE_MEMORY: there is no size for the widget '" + str(widget) +
       "'. Add it to widget_sizes in the lib/page_memory/page_sizes_*.cpp of your LVGL version.");
}

template <fixed W, class... Kids>
consteval std::size_t page_block_of(const node<W, Kids...>& n) {
  const std::size_t struct_bytes = struct_bytes_of(
    widget_sizes<std::conditional_t<sizeof...(Kids) == SIZE_MAX, void, override>>, W.sv());
  std::size_t bytes = page_block_bytes(struct_bytes) + page_block_bytes(spec_attr_size<std::conditional_t<sizeof...(Kids) == SIZE_MAX, void, override>>) +
                      (page_pointers_of_a_widget + set_members_of(n).size() * page_pointers_of_a_property) * sizeof(void*) +
                      page_bytes_of_a_widget +
                      layer_bytes(n) + copied_text_bytes(n);
  template for (constexpr auto k : kid_members<kids<Kids...>>) bytes += page_block_of(n.kids.[:k:]);
  return bytes;
}

template <const auto& Tree>
consteval std::size_t page_block_need() {
  if constexpr (built_with<>.page_memory)
    return page_block_of(Tree);
  else
    return 0;
}

template <const auto& Tree, page_options Hooks, bool InTree = false>
consteval page page_for() {
  return {sizeof(mounted<Tree>),
          alignof(mounted<Tree>),
          page_block_need<Tree>(),
          &page_identity<Tree>,
          &page_mount<Tree, InTree>,
          &page_end<Tree>,
          &page_abandon<Tree>,
          &page_root<Tree>,
          page_hook_of<Tree, Hooks, ^^page_options::on_shown>(),
          page_hook_of<Tree, Hooks, ^^page_options::on_front>(),
          Hooks.on_left};
}

}  // namespace detail

// The page of the tree `Tree`, for crui::page: constinit const crui::page home_page = crui::page_of<ui>;
// Its hooks are named as those of an arm: crui::page_of<ui, {.on_shown = &start, .on_front = &look}>.
template <const auto& Tree, detail::page_options Hooks = {}>
  requires tree_node<decltype(Tree)>
inline constexpr page page_of = detail::page_for<Tree, Hooks>();

namespace detail {

// The page of a tree that an arm in the same file shows.
template <const auto& Tree>
inline constexpr page arm_page = page_for<Tree, page_options{}, true>();

// ---- transitions ---------------------------------------------------------------------

// What crui::shown takes beside its state: crui::shown(current, {.enter = slide_in, .leave = slide_out}).
struct shown_options {
  // How many pages may be built at once: the one shown and the one that leaves, and above 2 the
  // pages shown most recently, kept hidden so that they come back without being built again.
  std::size_t alive = 2;
  // How the new page comes in, and how the old one goes. Without them the old page is deleted
  // before the new one is built.
  transition_spec enter{};
  transition_spec leave{};
  // The same when the change goes back: to a value that comes before the one shown, in the order
  // the enum declares them. Left out, they are .enter and .leave.
  transition_spec enter_back{};
  transition_spec leave_back{};
};

}  // namespace detail

namespace detail {

// The members of the animatable properties of a page's root, and their setters. Through D, so that
// the scan runs where a transition is written, not in every file that includes this header.
template <class D>
inline constexpr auto transition_members = std::define_static_array(
    std::meta::nonstatic_data_members_of(^^lazy_animatable<"obj", D>, std::meta::access_context::unchecked()));
template <class D>
inline constexpr std::span<const std::meta::info> transition_setters =
    std::define_static_array(animatable_setters<D>("obj"));
// For each member: 1 when it is a style property of the main part (`.opa`, `.translate_x`), moved
// by its style setter, and 0 when it is a setter of the widget.
template <class D>
inline constexpr std::span<const int> transition_styles = std::define_static_array(animatable_styles<D>("obj"));
// The axis a setter moves a widget along: 1 for x (`.x`, `.translate_x`), 2 for y, else 0. A page that only moves
// can be shown as a picture while it does. By the setter, which costs a comparison: the names would cost a scan.
consteval unsigned char axis_of_setter(std::meta::info setter) {
  if (setter == ^^lv_obj_set_x || setter == ^^lv_obj_set_style_translate_x) return 1;
  if (setter == ^^lv_obj_set_y || setter == ^^lv_obj_set_style_translate_y) return 2;
  return 0;
}

}  // namespace detail

// How a page of crui::shown enters or leaves: the arguments of crui::animate, for the root of the page.
//   constexpr auto slide_in = crui::transition({.x = {320 * px, 0 * px}}, tok.motion.slide_time, tok.motion.slide);
template <class D = void>
constexpr detail::transition_spec transition(const detail::lazy_animatable<"obj", D>& what, duration time,
                                             const easing& how = {}) {
  std::size_t properties = 0;
  detail::transition_spec t{.ms = static_cast<std::uint32_t>(time.ms), .how = how};
  template for (constexpr auto i : detail::indices<detail::transition_members<D>.size()>) {
    const auto& ends = what.[:detail::transition_members<D>[i]:];
    if (ends.is_set()) {
      ++properties;
      if constexpr (detail::transition_styles<D>[i] != 0)
        t.step = &detail::style_step<detail::transition_setters<D>[i], 0>;
      else
        t.step = &detail::animation_step<detail::transition_setters<D>[i]>;
      t.axis = detail::axis_of_setter(detail::transition_setters<D>[i]);
      t.from = detail::number_as<std::int32_t>(detail::lower(ends.from()));
      t.to = detail::number_as<std::int32_t>(detail::lower(ends.to()));
    }
  }
  contract_assert(properties == 1);  // one property; GCC 16.2 refuses pre() with a fold here
  detail::keep_checked(properties == 1);
  return t;
}

namespace detail {

// ---- the engine: what every crui::shown runs, no template ---------------------------------

// What one crui::shown knows at compile time, for each arm: the page it shows, or null, and how
// .on_shown is called.
struct shown_plan {
  const page* const* pages;
  void (*const* shown_hooks)(shown_slot&);  // .on_shown of each arm, or null
  void (*const* front_hooks)(shown_slot&);  // .on_front of each arm, or null
  std::size_t arms;
  std::size_t slot_size;   // 0: the pages are in other files, and the size is found at mount
  std::size_t slot_align;
  std::size_t slot_block;  // where a slot's block starts, with CPPREFLECTUI_PAGE_MEMORY; 0 without
  const transition_spec* moves;  // four for each arm: enter, leave, enter back, leave back, the arm's own or the shown-wide
  bool moving;                   // some page enters or leaves with a transition
  std::size_t (*arm_now)(const void* source);  // the arm of the state's value
  std::size_t (*rank_now)(const void* source);  // where the value stands among the enumerators; null for a bool
  const void* source;
};

// The run-time part of one crui::shown, inside its storage.
struct shown_core : watch_node, deferred_node {
  const shown_plan* plan = nullptr;
  lv_obj_t* holder = nullptr;
  lv_obj_t* glass = nullptr;  // over a leaving page, so that it takes no clicks
  std::span<shown_slot> slots;  // .alive of them, in the storage
  std::byte* block = nullptr;   // the memory of the slots from LVGL's heap, for pages of other files
  std::size_t slot_size = 0;
  std::size_t slot_block = 0;   // where the block of a slot starts in it; 0 without page memory
  std::size_t current = no_arm;  // the arm asked for last, also one that shows nothing
  std::uint32_t clock = 0;       // counts the pages that come to the front
  std::size_t rank = 0;          // where the value shown last stood among the enumerators
  bool back = false;             // the change that runs goes to a value before the one shown
  picture_room* room = nullptr;  // not null while the pages are shown as pictures
  taken_picture taken[2]{};      // the pictures of that time
  picture_painter painter{};     // queued when a picture moved
};

// A slot of pages of `size` bytes and alignment `align`, each with a block of `block` bytes after it:
// {its size, its alignment, where its block starts}.
consteval std::array<std::size_t, 3> slot_layout(std::size_t size, std::size_t align, std::size_t block) {
  if (block == 0) return {(size + align - 1) / align * align, align, 0};
  const std::size_t a = std::max(align, alignof(void*));
  const std::size_t at = (size + a - 1) / a * a;
  return {(at + block + a - 1) / a * a, a, at};
}

// How many pages may stay built and hidden: the slots that the page in front and a leaving page
// do not need.
inline std::size_t keep_room(const shown_core& c) { return c.slots.size() > 2 ? c.slots.size() - 2 : 0; }

inline bool has_transitions(const shown_plan& p) { return p.moving; }

// The transitions of the change that runs: the way back, or forward.
inline const transition_spec& enter_of(const shown_core& c, std::size_t arm) { return c.plan->moves[arm * 4 + (c.back ? 2 : 0)]; }
inline const transition_spec& leave_of(const shown_core& c, std::size_t arm) { return c.plan->moves[arm * 4 + (c.back ? 3 : 1)]; }

// The slot of the page that is shown or comes in, or null.
inline shown_slot* front_slot(shown_core& c) {
  for (auto& s : c.slots)
    if (s.phase == slot_phase::shown || s.phase == slot_phase::entering) return &s;
  return nullptr;
}

inline shown_slot* slot_in(shown_core& c, slot_phase p) {
  for (auto& s : c.slots)
    if (s.phase == p) return &s;
  return nullptr;
}

// The kept page of arm `k`, or null.
inline shown_slot* kept_slot(shown_core& c, std::size_t k) {
  for (auto& s : c.slots)
    if (s.phase == slot_phase::kept && s.arm == k) return &s;
  return nullptr;
}

// The kept page that was at the front longest ago, or null.
inline shown_slot* oldest_kept(shown_core& c) {
  shown_slot* oldest = nullptr;
  for (auto& s : c.slots)
    if (s.phase == slot_phase::kept && (oldest == nullptr || s.in_front_at < oldest->in_front_at)) oldest = &s;
  return oldest;
}

inline std::size_t kept_count(const shown_core& c) {
  std::size_t n = 0;
  for (const auto& s : c.slots) n += s.phase == slot_phase::kept ? 1 : 0;
  return n;
}

// The glass lies over the leaving pages and under the others, while a page leaves.
inline void place_glass(shown_core& c) {
  if (c.glass == nullptr) return;
  shown_slot* leaving = slot_in(c, slot_phase::leaving);
  if (leaving == nullptr) {
    lv_obj_set_hidden(c.glass, true);
    return;
  }
  lv_obj_move_to_index(leaving->holds->root(leaving->memory), 0);
  lv_obj_move_to_index(c.glass, 1);
  lv_obj_set_hidden(c.glass, false);
}

// Each step of a transition: the property of the page's root, and where it stands now.
void picture_moved(shown_core& c);

inline void transition_step(lv_anim_t* a, std::int32_t value) {
  auto& s = *static_cast<shown_slot*>(lv_anim_get_user_data(a));
  s.at = value;
  s.moving(s.holds->root(s.memory), value);
  picture_moved(*s.owner);
}

// What names a transition of a page to LVGL: LVGL finds an animation by its widget and its plain
// step, and the step of a transition is the custom one above. This one does nothing.
inline void transition_tag(void*, std::int32_t) {}

// Stops the transition of the page in `s`, where it stands.
inline void stop_transition(shown_slot& s) {
  lv_obj_t* root = s.holds != nullptr ? s.holds->root(s.memory) : nullptr;
  if (root != nullptr) lv_anim_delete(root, &transition_tag);
}

// The picture of a page that goes is free again.
inline void forget_picture(shown_slot& s) {
  for (auto& t : s.owner->taken)
    if (t.of == &s) t.of = nullptr;
}

// Ends the page of a slot, deleting its widgets.
inline void end_page(shown_slot& s) {
  if (s.holds == nullptr) return;
  forget_picture(s);
  stop_transition(s);
  s.holds->end(s.memory);
  s.holds = nullptr;
  s.arm = no_arm;
  s.phase = slot_phase::empty;
}

// A page that is no longer at the front: kept and hidden while there is room for kept pages, the
// one at the front longest ago dropped when there is not; else its widgets go.
inline void retire(shown_slot& s) {
  shown_core& c = *s.owner;
  if (keep_room(c) == 0) {
    end_page(s);
    return;
  }
  forget_picture(s);
  stop_transition(s);
  lv_obj_set_hidden(s.holds->root(s.memory), true);
  s.phase = slot_phase::kept;
  while (kept_count(c) > keep_room(c)) end_page(*oldest_kept(c));
}

// Ends the kept page at the front longest ago and gives its slot, or null when no page is kept.
inline shown_slot* slot_of_oldest_kept(shown_core& c) {
  shown_slot* oldest = oldest_kept(c);
  if (oldest != nullptr) end_page(*oldest);
  return oldest;
}

// A slot for a new page: an empty one, or the one of the kept page at the front longest ago.
inline shown_slot* free_slot(shown_core& c) {
  for (auto& s : c.slots)
    if (s.phase == slot_phase::empty) return &s;
  return slot_of_oldest_kept(c);
}

void transition_done(lv_anim_t* a);

// The time of the part of `t` that is left when it starts at `from` instead of at its start.
inline std::uint32_t part_of(const transition_spec& t, std::int32_t from) {
  const std::int64_t whole = std::int64_t{t.to} - t.from;
  const std::int64_t left = std::int64_t{t.to} - from;
  if (whole == 0) return t.ms;
  if (left * whole <= 0) return 0;
  return static_cast<std::uint32_t>(std::min<std::int64_t>(t.ms, std::int64_t{t.ms} * left / whole));
}

// LVGL deletes the animation of a transition: the page moves no more, or a newer transition of it has started.
inline void transition_gone(lv_anim_t*) { --pages_moving(); }

// Runs `t` on the root of the page in `s`, from `from`: its own start, or where the page stands.
inline void run_transition(shown_slot& s, const transition_spec& t, std::int32_t from) {
  lv_obj_t* root = s.holds->root(s.memory);
  stop_transition(s);
  // A page that moved along another property comes to rest in it first: this transition leaves it alone.
  if (s.moving != nullptr && s.moving != t.step) s.moving(root, s.rest);
  s.moving = t.step;
  s.rest = s.phase == slot_phase::entering ? t.to : t.from;
  s.at = from;
  s.axis = t.axis;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, root);
  lv_anim_set_exec_cb(&a, &transition_tag);
  lv_anim_set_custom_exec_cb(&a, &transition_step);
  lv_anim_set_values(&a, from, t.to);
  lv_anim_set_duration(&a, part_of(t, from));
  t.how.apply(&a);
  lv_anim_set_completed_cb(&a, &transition_done);
  lv_anim_set_deleted_cb(&a, &transition_gone);
  lv_anim_set_user_data(&a, &s);
  if (lv_anim_start(&a) != nullptr) {
    ++pages_moving();  // LVGL has counted off the transition this one took the place of
    return;
  }
  // Without memory for the animation the page takes its end at once.
  t.step(root, t.to);
  if (s.phase == slot_phase::leaving)
    retire(s);
  else
    s.phase = slot_phase::shown;
}

// Where a page that turns round starts: where it stands if the two transitions move the same
// property and it stands within the range of the new one, else at the start of the new one.
inline std::int32_t turning_from(const shown_slot& s, const transition_spec& next) {
  const bool within = (std::int64_t{s.at} - next.from) * (std::int64_t{s.at} - next.to) <= 0;
  return s.moving == next.step && within ? s.at : next.from;
}

inline void start_leave(shown_slot& s) {
  const transition_spec& leave = leave_of(*s.owner, s.arm);
  const std::int32_t from = s.phase == slot_phase::entering ? turning_from(s, leave) : leave.from;
  s.phase = slot_phase::leaving;
  if (leave.step != nullptr)
    run_transition(s, leave, from);
  else
    retire(s);
}

inline void start_enter(shown_slot& s, bool backwards) {
  const transition_spec& enter = enter_of(*s.owner, s.arm);
  const std::int32_t from = backwards ? turning_from(s, enter) : enter.from;
  s.phase = slot_phase::entering;
  if (enter.step != nullptr) {
    run_transition(s, enter, from);
  } else {
    s.phase = slot_phase::shown;
    s.axis = 0;
  }
}

void sync_pictures(shown_core& c, bool may_start);

inline void transition_done(lv_anim_t* a) {
  auto& s = *static_cast<shown_slot*>(lv_anim_get_user_data(a));
  shown_core& c = *s.owner;
  if (s.phase == slot_phase::entering) {
    s.phase = slot_phase::shown;
  } else if (s.phase == slot_phase::leaving) {
    retire(s);
    place_glass(c);
  }
  sync_pictures(c, false);
}

// Builds the page of arm `k` in the empty slot `s`. False when LVGL had no memory.
// Mounts page `p` in slot `s`: with page memory, what LVGL allocates meanwhile comes from the slot's block.
inline bool mount_in_block(shown_core& c, shown_slot& s, const page* p) {
  if constexpr (built_with<>.page_memory) {
    if (c.slot_block != 0) {
      const bool opened = open_page_block(s.memory + c.slot_block, p->block);
      const bool mounted = p->mount(s.memory, c.holder);
      if (opened) close_page_block();
      return mounted;
    }
  }
  return p->mount(s.memory, c.holder);
}

inline bool build_page(shown_core& c, shown_slot& s, std::size_t k) {
  const page* p = c.plan->pages[k];
  if (!mount_in_block(c, s, p)) return false;
  s.holds = p;
  s.arm = k;
  s.owner = &c;
  return true;
}

// .on_shown and .on_front of a page of another file, which the page carries.
inline void page_shown_hook(shown_slot& s) {
  if (s.holds->on_shown != nullptr) s.holds->on_shown(s);
}
inline void page_front_hook(shown_slot& s) {
  if (s.holds->on_front != nullptr) s.holds->on_front(s);
}

// A page comes to the front: its .on_front.
inline void to_front(shown_core& c, shown_slot& s) {
  s.in_front_at = ++c.clock;
  if (c.plan->front_hooks[s.arm] != nullptr) c.plan->front_hooks[s.arm](s);
}

// A kept page comes back to the front: shown again, not built again.
inline void reveal(shown_core& c, shown_slot& s, lv_group_t* focus) {
  lv_obj_set_hidden(s.holds->root(s.memory), false);
  start_enter(s, false);
  if (focus != nullptr) focus_first(focus, s.holds->root(s.memory));
  to_front(c, s);
}

// After a page is built: the focus if the old page had it, its .on_shown, then its .on_front.
inline void welcome(shown_core& c, shown_slot& s, lv_group_t* focus) {
  if (focus != nullptr) focus_first(focus, s.holds->root(s.memory));
  if (c.plan->shown_hooks[s.arm] != nullptr) c.plan->shown_hooks[s.arm](s);
  to_front(c, s);
}

// The old page is deleted before the new one is built: the heap holds one page at a time.
inline bool switch_at_once(shown_core& c, std::size_t k, lv_group_t* focus) {
  shown_slot* old = front_slot(c);
  // A kept page comes back first, so that the old page, kept in its turn, cannot push it out.
  if (shown_slot* kept = kept_slot(c, k)) {
    reveal(c, *kept, focus);
    if (old != nullptr) retire(*old);
    return true;
  }
  if (old != nullptr) retire(*old);
  if (c.plan->pages[k] == nullptr) return true;
  shown_slot& s = *free_slot(c);
  if (!build_page(c, s, k)) return false;
  s.phase = slot_phase::shown;
  welcome(c, s, focus);
  return true;
}

// A page asked for again while it leaves plays its leave backwards, and the page that came in
// leaves in its place.
inline bool come_back(shown_core& c, shown_slot& back) {
  if (shown_slot* front = front_slot(c)) start_leave(*front);
  start_enter(back, true);
  place_glass(c);
  to_front(c, back);
  return true;
}

// Brings the page of arm `k` in: a kept one comes back, any other is built in a free slot.
inline bool bring_in(shown_core& c, std::size_t k, lv_group_t* focus) {
  if (shown_slot* kept = kept_slot(c, k)) {
    reveal(c, *kept, focus);
    return true;
  }
  shown_slot& s = *free_slot(c);
  if (!build_page(c, s, k)) return false;
  start_enter(s, false);
  welcome(c, s, focus);
  return true;
}

// The new page is built in a free slot before the old one leaves. A page that still leaves
// is cut, so that two pages at most are alive.
inline bool switch_with_transition(shown_core& c, std::size_t k, lv_group_t* focus) {
  if (shown_slot* leaving = slot_in(c, slot_phase::leaving)) {
    if (leaving->arm == k) return come_back(c, *leaving);
    // Cut: kept if there is room, without pushing out the page that is asked for.
    if (shown_slot* kept = kept_slot(c, k)) kept->in_front_at = ++c.clock;
    retire(*leaving);
  }
  shown_slot* front = front_slot(c);
  if (front != nullptr) start_leave(*front);
  const bool ok = c.plan->pages[k] == nullptr || bring_in(c, k, focus);
  place_glass(c);
  return ok;
}

// Shows arm `k`. False when LVGL had no memory for its page; then nothing new is shown.
inline bool show_arm(shown_core& c, std::size_t k) {
  if (c.current == k) return true;
  c.current = k;
  if (c.plan->rank_now != nullptr) {
    const std::size_t rank = c.plan->rank_now(c.plan->source);
    c.back = rank < c.rank;
    c.rank = rank;
  }
  lv_group_t* focus = focus_below(c.holder);
  return has_transitions(*c.plan) ? switch_with_transition(c, k, focus) : switch_at_once(c, k, focus);
}

inline void shown_changed(watch_node& w) {
  auto& c = static_cast<shown_core&>(w);
  if (c.plan->arm_now(c.plan->source) != c.current) defer(c, c.holder);
}

// ---- pages as pictures ------------------------------------------------------------------
//
// A page that slides is drawn again for each frame, the whole of it. A display that was given room for pictures
// (display.slide_with) and whose panel shows pictures by itself (crui::picture_panel) gets, for the time of a
// slide, a picture of each page and where it stands; LVGL draws nothing until the slide ends. It needs every
// page that moves to move along x or y only, and the node to be all that can be seen on the display.

// Whether LVGL draws nothing of the widget, of its children and of what a handler paints on it: it is hidden or
// fully transparent. A look, a ground or a handler is not asked: LVGL's public API does not say whether a handler
// paints, so only what LVGL itself skips counts.
inline bool unseen(lv_obj_t* o) { return lv_obj_is_hidden(o) || lv_obj_get_style_opa(o, LV_PART_MAIN) <= LV_OPA_MIN; }

// Whether no child of `parent` but `one` can be seen.
inline bool alone_in(lv_obj_t* parent, lv_obj_t* one) {
  for (std::uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
    lv_obj_t* child = lv_obj_get_child(parent, static_cast<std::int32_t>(i));
    if (child != one && !unseen(child)) return false;
  }
  return true;
}

// Whether the holder is all that can be seen on its display: nothing in sight on the layers above the screens,
// and none beside each widget from the holder up to the screen that is shown. A widget beside them that is
// hidden or fully transparent, such as a strip that only takes a swipe, would not be in the pictures either.
inline bool alone_on_its_display(lv_obj_t* holder) {
  lv_display_t* d = lv_obj_get_display(holder);
  if (!alone_in(lv_display_get_layer_top(d), nullptr) || !alone_in(lv_display_get_layer_sys(d), nullptr)) return false;
  if (lv_obj_get_screen(holder) != lv_display_get_screen_active(d)) return false;
  for (lv_obj_t* o = holder; lv_obj_get_parent(o) != nullptr; o = lv_obj_get_parent(o))
    if (!alone_in(lv_obj_get_parent(o), o)) return false;
  return true;
}

// Whether nothing but the holder's pages can be seen on its display.
inline bool fills_its_display(lv_obj_t* holder) {
  if (!alone_on_its_display(holder)) return false;
  lv_display_t* d = lv_obj_get_display(holder);
  lv_area_t where;
  lv_obj_get_coords(holder, &where);
  return where.x1 == 0 && where.y1 == 0 && lv_area_get_width(&where) == lv_display_get_horizontal_resolution(d) &&
         lv_area_get_height(&where) == lv_display_get_vertical_resolution(d);
}

// The room of the holder's display, when the node may use it now.
inline picture_room* room_for(shown_core& c) {
  display* d = display_of_raw(lv_obj_get_display(c.holder));
  if (d == nullptr) return nullptr;
  picture_room& room = display_access::room(*d);
  const bool usable = room.show != nullptr && room.memory != nullptr && (room.user == nullptr || room.user == &c);
  return usable && fills_its_display(c.holder) ? &room : nullptr;
}

// A page that can be seen: shown, entering or leaving.
inline bool in_sight(const shown_slot& s) {
  return s.phase == slot_phase::shown || s.phase == slot_phase::entering || s.phase == slot_phase::leaving;
}

inline bool in_transition(const shown_slot& s) {
  return s.phase == slot_phase::entering || s.phase == slot_phase::leaving;
}

inline taken_picture* picture_of(shown_core& c, const shown_slot& s) {
  for (auto& t : c.taken)
    if (t.of == &s) return &t;
  return nullptr;
}

// Whether the pages in sight can be pictures now: one of them moves, each that moves moves along an axis, and
// there are no more of them than pictures.
inline bool pictures_fit(const shown_core& c) {
  std::size_t seen = 0, moving = 0;
  for (const auto& s : c.slots) {
    if (!in_sight(s)) continue;
    ++seen;
    if (!in_transition(s)) continue;
    if (s.axis == 0) return false;
    ++moving;
  }
  return moving != 0 && seen <= std::size(c.taken);
}

// The format a picture is taken in for a display of `shows`, or unknown when LVGL takes none that fits.
inline lv_color_format_t picture_format(lv_color_format_t shows) {
  if (shows == LV_COLOR_FORMAT_RGB565_SWAPPED) return LV_COLOR_FORMAT_RGB565;
  const bool taken = shows == LV_COLOR_FORMAT_RGB565 || shows == LV_COLOR_FORMAT_RGB888 || shows == LV_COLOR_FORMAT_XRGB8888 ||
                     shows == LV_COLOR_FORMAT_ARGB8888;
  return taken ? shows : LV_COLOR_FORMAT_UNKNOWN;
}

// Swaps the two bytes of each pixel of 16 bits. Byte by byte: on a chip that cannot load an unaligned word, a loop
// over words is the slower one.
inline void swap_pairs(std::byte* at, std::size_t bytes) {
  for (std::size_t i = 0; i + 1 < bytes; i += 2) std::swap(at[i], at[i + 1]);
}

// Takes the picture of the page in `s` into picture `index` of the room. False when it does not fit.
inline bool take_picture(shown_core& c, picture_room& room, const shown_slot& s, std::size_t index) {
  lv_obj_t* root = s.holds->root(s.memory);
  const lv_color_format_t shows = lv_display_get_color_format(lv_obj_get_display(root));
  const lv_color_format_t format = picture_format(shows);
  if (format == LV_COLOR_FORMAT_UNKNOWN) return false;
  lv_obj_update_layout(root);
  lv_draw_buf_t buffer;
  const std::uint32_t stride = lv_draw_buf_width_to_stride(static_cast<std::uint32_t>(room.width), format);
  if (lv_draw_buf_init(&buffer, static_cast<std::uint32_t>(room.width), static_cast<std::uint32_t>(room.height), format, stride,
                       room.memory + index * room.each, static_cast<std::uint32_t>(room.each)) != LV_RESULT_OK)
    return false;
  if (lv_snapshot_take_to_draw_buf(root, format, &buffer) != LV_RESULT_OK) return false;
  if (shows == LV_COLOR_FORMAT_RGB565_SWAPPED) {
    // The display's bytes, so that a panel only copies them.
    swap_pairs(room.memory + index * room.each, std::size_t{buffer.header.stride} * buffer.header.h);
  }
  c.taken[index] = {.of = &s,
                    .width = static_cast<std::int32_t>(buffer.header.w),
                    .height = static_cast<std::int32_t>(buffer.header.h),
                    .margin = (static_cast<std::int32_t>(buffer.header.w) - lv_obj_get_width(root)) / 2,
                    .stride = buffer.header.stride};
  return true;
}

// Where the picture of a page stands on the screen: where its transition has moved it.
inline area place_of(const shown_core& c, const taken_picture& t) {
  const shown_slot& s = *t.of;
  lv_area_t holder;
  lv_obj_get_coords(c.holder, &holder);
  return {holder.x1 - t.margin + (s.axis == 1 ? s.at : 0), holder.y1 - t.margin + (s.axis == 2 ? s.at : 0), t.width, t.height};
}

// Shows the pictures where their pages stand: a page that leaves under the others.
inline void show_pictures(shown_core& c) {
  placed_picture placed[std::size(c.taken)];
  std::size_t n = 0;
  for (const bool leaving : {true, false})
    for (std::size_t i = 0; i < std::size(c.taken); ++i) {
      const taken_picture& t = c.taken[i];
      if (t.of == nullptr || (t.of->phase == slot_phase::leaving) != leaving) continue;
      placed[n++] = {.pixels = {c.room->memory + i * c.room->each, t.stride * static_cast<std::size_t>(t.height)},
                     .stride = t.stride,
                     .where = place_of(c, t)};
    }
  c.room->show(c.room->panel, placed, n);
  ++c.room->shown;
}

inline void paint_pictures(deferred_node& d) {
  shown_core& c = *static_cast<picture_painter&>(d).core;
  if (c.room != nullptr) show_pictures(c);
}

inline void show_pictures_again(const void* core) { show_pictures(*const_cast<shown_core*>(static_cast<const shown_core*>(core))); }

inline void picture_moved(shown_core& c) {
  if (c.room != nullptr) defer(c.painter, c.holder);
}

// Gives the display back to LVGL. With `widgets` the pages are shown again where they stand; without, the
// node ends and LVGL deletes them next.
inline void end_pictures(shown_core& c, bool widgets) {
  if (c.room == nullptr) return;
  deferred().remove(c.painter);
  if (widgets) show_pictures(c);
  lv_display_t* d = lv_obj_get_display(c.holder);
  c.room->muted = false;
  c.room->user = nullptr;
  c.room = nullptr;
  lv_display_enable_invalidation(d, true);
  lv_obj_invalidate(lv_display_get_screen_active(d));  // LVGL draws over the pictures
  for (auto& t : c.taken) {
    if (widgets && t.of != nullptr && t.of->holds != nullptr && in_sight(*t.of))
      lv_obj_set_hidden(t.of->holds->root(t.of->memory), false);
    t.of = nullptr;
  }
}

// Takes a picture of each page in sight that has none. False when one does not fit.
inline bool picture_the_pages(shown_core& c, picture_room& room, bool& took) {
  for (auto& s : c.slots) {
    if (!in_sight(s) || picture_of(c, s) != nullptr) continue;
    std::size_t index = 0;
    while (c.taken[index].of != nullptr) ++index;
    if (!take_picture(c, room, s, index)) return false;
    took = true;
  }
  return true;
}

// Taking a picture takes the time of several frames, which the transitions that have started would skip: each
// starts again from where it stands.
inline void start_again(shown_core& c) {
  for (auto& s : c.slots) {
    if (!in_transition(s)) continue;
    const transition_spec& t = s.phase == slot_phase::entering ? enter_of(c, s.arm) : leave_of(c, s.arm);
    if (t.step == s.moving) run_transition(s, t, s.at);
  }
}

// The room the pages can be pictures in now, or null: the one in use, or with `may_start` the display's.
inline picture_room* room_now(shown_core& c, bool may_start) {
  if (!pictures_fit(c)) return nullptr;
  if (c.room != nullptr) return c.room;
  return may_start ? room_for(c) : nullptr;
}

// The pages are widgets again, and a picture taken before the room was in use is forgotten.
inline void drop_pictures(shown_core& c) {
  if (c.room == nullptr)
    for (auto& t : c.taken) t.of = nullptr;
  end_pictures(c, true);
}

// The node takes the display: LVGL draws nothing, and what it has drawn does not reach the panel.
inline void begin_pictures(shown_core& c, picture_room& room) {
  c.room = &room;
  room.user = &c;
  room.again = &show_pictures_again;
  room.muted = true;
  c.painter.core = &c;
  c.painter.run = &paint_pictures;
  lv_display_enable_invalidation(lv_obj_get_display(c.holder), false);
}

// After a change of the pages or the end of a transition: the pages are pictures while they slide and the
// display has room, and widgets again when the last of them stands. Pictures start with a change of the pages
// only: the end of one transition beside another that goes on takes no picture for what is left of it.
inline void sync_pictures(shown_core& c, bool may_start) {
  picture_room* room = room_now(c, may_start);
  bool took = false;
  if (room == nullptr || !picture_the_pages(c, *room, took)) {
    drop_pictures(c);
    return;
  }
  if (c.room == nullptr) begin_pictures(c, *room);
  for (const auto& t : c.taken)
    if (t.of != nullptr) lv_obj_set_hidden(t.of->holds->root(t.of->memory), true);
  if (took) start_again(c);
  picture_moved(c);
}

inline void shown_run(deferred_node& d) {
  auto& c = static_cast<shown_core&>(d);
  static_cast<void>(show_arm(c, c.plan->arm_now(c.plan->source)));
  sync_pictures(c, true);
}

// The memory of the slots: in the storage when the compiler knows every page's size, else one
// block of LVGL's heap of two slots of the largest page. False when LVGL had none.
// With page memory and pages of other files, each slot is one allocation of the shared pool: a block
// stays until LVGL has freed the last of its page, which may be after the node ended.
inline bool take_slots(shown_core& c) {
  std::size_t size = 0;
  std::size_t align = 1;
  std::size_t block = 0;
  for (std::size_t k = 0; k < c.plan->arms; ++k)
    if (const page* p = c.plan->pages[k]; p != nullptr) {
      size = std::max(size, p->size);
      align = std::max(align, p->align);
      block = std::max(block, p->block);
    }
  const std::size_t a = std::max(align, alignof(void*));
  const std::size_t at = (size + a - 1) / a * a;
  const std::size_t stride = at + (block + a - 1) / a * a;
  const outside_pages_while lives_past_the_node;
  for (auto& s : c.slots) {
    s.taken = static_cast<std::byte*>(lv_malloc(stride + a));
    if (s.taken == nullptr) return false;
    const auto from = reinterpret_cast<std::uintptr_t>(s.taken);
    s.memory = s.taken + (a - from % a) % a;
    s.owner = &c;
  }
  c.slot_size = stride;
  c.slot_block = at;
  return true;
}

inline bool give_slots(shown_core& c, std::span<shown_slot> slots, std::byte* room) {
  c.slots = slots;
  std::size_t size = c.plan->slot_size;
  std::size_t align = c.plan->slot_align;
  if constexpr (built_with<>.page_memory)
    if (size == 0) return take_slots(c);
  if (size == 0) {
    for (std::size_t k = 0; k < c.plan->arms; ++k)
      if (const page* p = c.plan->pages[k]; p != nullptr) {
        size = std::max(size, p->size);
        align = std::max(align, p->align);
      }
    size = (size + align - 1) / align * align;
    c.block = static_cast<std::byte*>(lv_malloc(c.slots.size() * size + align));
    if (c.block == nullptr) return false;
    const auto at = reinterpret_cast<std::uintptr_t>(c.block);
    room = c.block + (align - at % align) % align;
  }
  for (std::size_t i = 0; i < c.slots.size(); ++i) {
    c.slots[i].memory = room + i * size;
    c.slots[i].owner = &c;
  }
  c.slot_size = size;
  c.slot_block = c.plan->slot_block;
  return true;
}

// A transparent widget that catches the clicks over a leaving page, and keeps an encoder's turns from it.
// A swipe that begins on the glass belongs to the page at the front: the glass keeps the press from the
// page that leaves, not the swipe from the one that comes.
inline void glass_swiped_cb(lv_event_t* e) {
  auto& c = *static_cast<shown_core*>(lv_event_get_user_data(e));
  shown_slot* front = front_slot(c);
  if (front == nullptr) return;
  // As LVGL does for a press on the page itself: the first widget from its root up that keeps gestures.
  lv_obj_t* taker = front->holds->root(front->memory);
  while (taker != nullptr && lv_obj_is_gesture_bubble(taker)) taker = lv_obj_get_parent(taker);
  if (taker != nullptr) lv_obj_send_event(taker, LV_EVENT_GESTURE, lv_event_get_param(e));
}

inline bool make_glass(shown_core& c) {
  if (!c.plan->moving) return true;
  c.glass = lv_obj_create(c.holder);
  if (c.glass == nullptr) return false;
  lv_obj_remove_style_all(c.glass);
  lv_obj_add_event_cb(c.glass, &turn_stop_cb, LV_EVENT_ROTARY, nullptr);
  lv_obj_add_event_cb(c.glass, &glass_swiped_cb, LV_EVENT_GESTURE, &c);
  lv_obj_set_gesture_bubble(c.glass, false);  // LVGL sends a swipe to a widget that keeps it
  lv_obj_set_size(c.glass, lv_pct(100), lv_pct(100));
  lv_obj_set_hidden(c.glass, true);
  return true;
}

// Whether no page of another file has an .on_left, which a state would never call: only a
// crui::navigator has a history.
inline bool no_page_waits_for_a_history(const shown_plan& plan) {
  for (std::size_t k = 0; k < plan.arms; ++k)
    if (plan.pages[k] != nullptr && plan.pages[k]->on_left != nullptr) return false;
  return true;
}

// Starts the node: its slots, its glass, the page of the state's value, and its watcher.
inline bool start_shown(shown_core& c, std::span<shown_slot> slots, std::byte* room, watch_list& watchers) {
  if (!give_slots(c, slots, room) || !make_glass(c)) return false;
  // A page that slides lies partly outside the holder, which LVGL takes for content to scroll to: a finger
  // that moved then scrolled the holder, and LVGL sends no swipe once a scroll has started.
  lv_obj_set_scrollable(c.holder, false);
  if (c.changed == nullptr) {  // a crui::navigator brings its own two functions
    contract_assert(no_page_waits_for_a_history(*c.plan));
    c.changed = &shown_changed;
    c.run = &shown_run;
  }
  watchers.append(c);
  const std::size_t k = c.plan->arm_now(c.plan->source);
  c.current = k;
  if (c.plan->rank_now != nullptr) c.rank = c.plan->rank_now(c.plan->source);
  if (c.plan->pages[k] == nullptr) return true;
  shown_slot& s = c.slots[0];
  if (!build_page(c, s, k)) return false;
  s.phase = slot_phase::shown;
  welcome(c, s, nullptr);
  return true;
}

// The node's storage ends while its widgets still exist; LVGL deletes them next, with the holder.
inline void stop_shown(shown_core& c) noexcept {
  watch_list::remove(c);
  deferred().remove(c);
  end_pictures(c, false);
  for (auto& s : c.slots) {
    if (s.holds == nullptr) continue;
    stop_transition(s);
    s.holds->abandon(s.memory);
    s.holds = nullptr;
  }
  if constexpr (built_with<>.page_memory)
    if (c.slot_block != 0)
      for (auto& s : c.slots) {
        if (s.memory != nullptr) abandon_page_block(s.memory + c.slot_block, s.taken);
        s.taken = nullptr;
      }
  lv_free(c.block);
  c.block = nullptr;
}

// ---- the node ------------------------------------------------------------------------

template <class S, class... Arms>
struct shown_node {
  using value_type = value_of<S>;
  static constexpr std::size_t arm_count = sizeof...(Arms);

  const S* source;
  shown_options options{};
  kids<Arms...> arms{};

  // The arms: crui::shown(state)[crui::is<a>(tree), crui::is<b>(), crui::otherwise(other)]. Variadic,
  // so that two arms are not read as one comma expression.
  template <class... A>
    requires(sizeof...(Arms) == 0)
  constexpr shown_node<S, A...> operator[](const A&... a) const {
    static_assert(shown_problem<value_type, A...>().empty(), shown_problem<value_type, A...>());
    return {source, options, {a...}};
  }

  template <std::size_t K, const auto& Tree, std::size_t... Path>
  static constexpr const auto& arm() {
    return kid<K>(descend<Path...>(Tree).arms);
  }

  template <std::size_t K, const auto& Tree, std::size_t... Path>
  using arm_type = std::remove_cvref_t<decltype(arm<K, Tree, Path...>())>;

  // Whether arm K shows a tree of this file, or a page of another file.
  template <std::size_t K, const auto& Tree, std::size_t... Path>
  static consteval bool has_tree() {
    return arm_shows_tree<arm_type<K, Tree, Path...>> && !arm_shows_page<arm_type<K, Tree, Path...>>;
  }
  template <std::size_t K, const auto& Tree, std::size_t... Path>
  static consteval bool has_page() {
    return arm_shows_page<arm_type<K, Tree, Path...>>;
  }

  template <std::size_t K, const auto& Tree, std::size_t... Path>
  static consteval std::meta::info tree_of() {
    return std::meta::reflect_object(*arm<K, Tree, Path...>().tree);
  }

  // A function of .on_shown or .on_front (Hook) that takes another tree than its arm shows, as an
  // error, or nothing.
  template <std::size_t K, auto Hook, const auto& Tree, std::size_t... Path>
  static consteval std::string one_hook_problem(std::string_view name) {
    constexpr const auto& hook = arm<K, Tree, Path...>().options.[:Hook:];
    if constexpr (!is_null(hook.tree)) {
      if constexpr (has_page<K, Tree, Path...>())
        return "crui::shown: a page of another file takes its " + str(name) +
               " in its own file: constinit const crui::page home_page = crui::page_of<ui, {" + str(name) + " = &f}>;";
      if (std::meta::reflect_constant(hook.tree) !=
          std::meta::reflect_constant(static_cast<const void*>(arm<K, Tree, Path...>().tree)))
        return "crui::shown: the function of " + str(name) + " takes the crui::held of another tree than its arm shows. " +
               "Write void f(crui::held<" + str(std::meta::display_string_of(tree_of<K, Tree, Path...>())) + ">).";
    }
    return {};
  }

  // .on_left of an arm where it can never run, as an error, or nothing.
  template <std::size_t K, const auto& Tree, std::size_t... Path>
  static consteval std::string left_problem() {
    if (is_null(arm<K, Tree, Path...>().options.on_left)) return {};
    if (!is_navigator<S>)
      return "crui::shown: .on_left runs when a screen leaves the history of a crui::navigator, and a state has no history. "
             "Show a crui::navigator (crui/navigator.hpp), or follow the state with a crui::effect.";
    if constexpr (has_page<K, Tree, Path...>())
      return "crui::shown: a page of another file takes its .on_left in its own file: "
             "constinit const crui::page home_page = crui::page_of<ui, {.on_left = &f}>;";
    return {};
  }

  // .no_back_swipe of an arm where no gesture goes back, as an error, or nothing.
  template <std::size_t K, const auto& Tree, std::size_t... Path>
  static consteval std::string back_swipe_problem() {
    if (!arm<K, Tree, Path...>().options.no_back_swipe || is_navigator<S>) return {};
    return "crui::shown: .no_back_swipe is about the gesture that goes back in a crui::navigator, and a state has none. "
           "Show a crui::navigator (crui/navigator.hpp), or leave the option out.";
  }

  template <std::size_t K, const auto& Tree, std::size_t... Path>
  static consteval std::string hook_problem() {
    if (const auto left = left_problem<K, Tree, Path...>(); !left.empty()) return left;
    if (const auto swipe = back_swipe_problem<K, Tree, Path...>(); !swipe.empty()) return swipe;
    const auto shown = one_hook_problem<K, ^^arm_options::on_shown, Tree, Path...>(".on_shown");
    return shown.empty() ? one_hook_problem<K, ^^arm_options::on_front, Tree, Path...>(".on_front") : shown;
  }

  // A tree shown by two arms, or a function of .on_shown for another tree, as an error, or nothing.
  template <const auto& Tree, std::size_t... Path>
  static consteval std::string_view tree_problem() {
    std::vector<std::meta::info> seen;
    std::string problem;
    template for (constexpr auto k : indices<arm_count>) {
      if constexpr (has_tree<k, Tree, Path...>() || has_page<k, Tree, Path...>()) {
        constexpr auto t = tree_of<k, Tree, Path...>();
        if (problem.empty() && std::ranges::contains(seen, t))
          problem = "crui::shown shows the tree " + str(std::meta::display_string_of(t)) +
                    " in two arms. Name both values in one arm: crui::is<a, b>(" + str(std::meta::display_string_of(t)) + ").";
        seen.push_back(t);
        if (problem.empty()) problem = hook_problem<k, Tree, Path...>();
      }
    }
    return problem.empty() ? std::string_view{} : std::string_view{std::define_static_string(problem)};
  }

  template <const auto& Tree, std::size_t... Path>
  static consteval std::string_view options_problem() {
    constexpr const auto& o = descend<Path...>(Tree).options;
    if (o.alive == 0) return "crui::shown needs a slot for the page it shows: .alive = 1 or more.";
    if (o.alive == 1 && any_moves<Tree, Path...>())
      return "crui::shown: a page that enters or leaves is alive beside the other one, so .enter and .leave need .alive = 2.";
    return {};
  }

  // The page of arm K: a tree of this file as a page, or the page of another file.
  template <std::size_t K, const auto& Tree, std::size_t... Path>
  static consteval const page* page_at() {
    if constexpr (has_page<K, Tree, Path...>())
      return arm<K, Tree, Path...>().tree;
    else if constexpr (has_tree<K, Tree, Path...>())
      return &arm_page<*arm<K, Tree, Path...>().tree>;
    else
      return nullptr;
  }

  // .on_shown or .on_front (Hook) of a tree of this file, given in its arm.
  template <std::size_t K, auto Hook, const auto& Tree, std::size_t... Path>
  static void call_hook(shown_slot& s) {
    constexpr auto& T = *arm<K, Tree, Path...>().tree;
    const auto handle = held_access::make<T>(&s, &page_find<T>);
    arm<K, Tree, Path...>().options.[:Hook:].call(&handle);
  }

  // The function that calls Hook of arm K: the page's own for a page of another file, read when it
  // is shown since its value is in that file; the arm's for a tree of this file; or null.
  template <std::size_t K, auto Hook, const auto& Tree, std::size_t... Path>
  static consteval void (*hook_at())(shown_slot&) {
    if constexpr (has_page<K, Tree, Path...>())
      return Hook == ^^arm_options::on_shown ? &page_shown_hook : &page_front_hook;
    else if constexpr (has_tree<K, Tree, Path...>()) {
      if constexpr (!is_null(arm<K, Tree, Path...>().options.[:Hook:].tree)) return &call_hook<K, Hook, Tree, Path...>;
    }
    return nullptr;
  }

  // The largest page of this file, when every page with a tree is of this file; else 0.
  template <const auto& Tree, std::size_t... Path>
  static consteval std::array<std::size_t, 3> slot_of() {
    std::size_t size = 0;
    std::size_t align = 1;
    std::size_t block = 0;
    bool other_file = false;
    template for (constexpr auto k : indices<arm_count>) {
      if constexpr (has_page<k, Tree, Path...>()) other_file = true;
      if constexpr (has_tree<k, Tree, Path...>()) {
        size = std::max(size, arm_page<*arm<k, Tree, Path...>().tree>.size);
        align = std::max(align, arm_page<*arm<k, Tree, Path...>().tree>.align);
        block = std::max(block, arm_page<*arm<k, Tree, Path...>().tree>.block);
      }
    }
    if (other_file) return {0, 1, 0};
    return slot_layout(size, align, block);
  }

  template <auto... Values>
  static bool matches(value_type v, std::type_identity<one_of<Values...>>) {
    return ((v == static_cast<value_type>(Values)) || ...);
  }
  static bool matches(value_type, std::type_identity<anything>) { return true; }

  // The arm of the value of the state.
  template <const auto& Tree, std::size_t... Path>
  static std::size_t arm_now(const void* source) {
    return arm_of<Tree, Path...>(static_cast<const S*>(source)->get());
  }

  template <const auto& Tree, std::size_t... Path>
  static std::size_t arm_of(value_type v) {
    std::size_t found = no_arm;
    template for (constexpr auto k : indices<arm_count>) {
      using pattern = typename tree_arm_pattern<arm_type<k, Tree, Path...>>::type;
      if (found == no_arm && matches(v, std::type_identity<pattern>{})) found = k;
    }
    return found;
  }

  // The first of the specs that is given: the arm's own, else the shown-wide one.
  static consteval transition_spec first_given(const transition_spec& a, const transition_spec& b, const transition_spec& c) {
    return !is_null(a.step) ? a : (!is_null(b.step) ? b : c);
  }

  // The four transitions of arm K, in the order of shown_plan::moves. A page that comes in
  // takes its own .enter (back: .enter_back, else .enter), else the ones of crui::shown, whose
  // way back is .enter_back, else .enter.
  template <std::size_t K, const auto& Tree, std::size_t... Path>
  static consteval void arm_moves(transition_spec* out) {
    constexpr const auto& o = descend<Path...>(Tree).options;
    constexpr const auto& a = arm<K, Tree, Path...>().options;
    out[0] = first_given(a.enter, o.enter, o.enter);
    out[1] = first_given(a.leave, o.leave, o.leave);
    out[2] = first_given(a.enter_back, a.enter, first_given(o.enter_back, o.enter, o.enter));
    out[3] = first_given(a.leave_back, a.leave, first_given(o.leave_back, o.leave, o.leave));
  }

  template <const auto& Tree, std::size_t... Path, std::size_t... K>
  static consteval bool any_arm_moves(std::index_sequence<K...>) {
    bool any = false;
    ((any = any || !is_null(arm<K, Tree, Path...>().options.enter.step) || !is_null(arm<K, Tree, Path...>().options.leave.step) ||
            !is_null(arm<K, Tree, Path...>().options.enter_back.step) || !is_null(arm<K, Tree, Path...>().options.leave_back.step)),
     ...);
    return any;
  }

  template <const auto& Tree, std::size_t... Path>
  static consteval bool any_moves() {
    constexpr const auto& o = descend<Path...>(Tree).options;
    return !is_null(o.enter.step) || !is_null(o.leave.step) || !is_null(o.enter_back.step) || !is_null(o.leave_back.step) ||
           any_arm_moves<Tree, Path...>(std::make_index_sequence<arm_count>{});
  }

  // Where the state's value stands among the enumerators: the direction of a change. None for a bool.
  static std::size_t rank_of(const void* source) {
    return enumerator_index(static_cast<const S*>(source)->get());
  }
  static consteval std::size_t (*rank_function())(const void*) {
    if constexpr (std::is_enum_v<value_type>) return &rank_of;
    return nullptr;
  }

  template <const auto& Tree, std::size_t... Path>
  struct parts {
    static constexpr std::array<const page*, arm_count> pages = []<std::size_t... K>(std::index_sequence<K...>) {
      return std::array<const page*, arm_count>{page_at<K, Tree, Path...>()...};
    }(std::make_index_sequence<arm_count>{});
    static constexpr std::array<void (*)(shown_slot&), arm_count> shown_hooks = []<std::size_t... K>(std::index_sequence<K...>) {
      return std::array<void (*)(shown_slot&), arm_count>{hook_at<K, ^^arm_options::on_shown, Tree, Path...>()...};
    }(std::make_index_sequence<arm_count>{});
    static constexpr std::array<void (*)(shown_slot&), arm_count> front_hooks = []<std::size_t... K>(std::index_sequence<K...>) {
      return std::array<void (*)(shown_slot&), arm_count>{hook_at<K, ^^arm_options::on_front, Tree, Path...>()...};
    }(std::make_index_sequence<arm_count>{});
    static constexpr std::array<transition_spec, arm_count * 4> moves = []<std::size_t... K>(std::index_sequence<K...>) {
      std::array<transition_spec, arm_count * 4> all{};
      ((arm_moves<K, Tree, Path...>(all.data() + K * 4)), ...);
      return all;
    }(std::make_index_sequence<arm_count>{});
    static constexpr auto slot = slot_of<Tree, Path...>();
    static constexpr shown_plan plan{pages.data(),
                                     shown_hooks.data(),
                                     front_hooks.data(),
                                     arm_count,
                                     slot[0],
                                     slot[1],
                                     slot[2],
                                     moves.data(),
                                     any_moves<Tree, Path...>(),
                                     &arm_now<Tree, Path...>,
                                     rank_function(),
                                     descend<Path...>(Tree).source};
  };

  // What one crui::shown keeps while its widget exists: see shown_core. Its slots are here when
  // the compiler knows the size of every page; else they come from LVGL's heap at mount.
  template <const auto& Tree, std::size_t... Path>
  struct storage : shown_core {
    static constexpr std::size_t alive = descend<Path...>(Tree).options.alive;
    std::array<shown_slot, alive> places{};
    alignas(parts<Tree, Path...>::slot[1]) std::byte room[std::max<std::size_t>(1, parts<Tree, Path...>::slot[0] * alive)];

    storage() = default;
    storage(const storage&) = delete;
    storage& operator=(const storage&) = delete;
    ~storage() { stop_shown(*this); }
  };

  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, build_state& st) {
    static_assert(options_problem<Tree, Path...>().empty(), options_problem<Tree, Path...>());
    static_assert(tree_problem<Tree, Path...>().empty(), tree_problem<Tree, Path...>());
    auto& s = storage_of<Tree, Path...>(st);
    s.plan = &parts<Tree, Path...>::plan;
    s.holder = parent;
    if (!start_shown(s, s.places, s.room, graph_access::watchers(*descend<Path...>(Tree).source))) st.ok = false;
    return parent;
  }
};

// crui::when(flag)[tree]: the tree while the flag is true, nothing while it is false.
template <class S>
struct when_node {
  const S* source;
  shown_options options{};

  template <class T>
    requires tree_node<T> || std::same_as<T, page>
  constexpr auto operator[](const T& tree) const {
    using shows = tree_arm<one_of<true>, T>;
    using hides = tree_arm<one_of<false>, void>;
    return shown_node<S, shows, hides>{source, options, {shows{&tree, {}}, hides{}}};
  }
};

}  // namespace detail

template <class S, class... Arms>
inline constexpr bool detail::is_structural<detail::shown_node<S, Arms...>> = true;
template <class S, class... Arms>
inline constexpr bool detail::sole_child<detail::shown_node<S, Arms...>> = true;

// Shows the arm of the value of `state`: crui::shown(current)[crui::is<page::home>(home_ui), ...].
// With transitions: crui::shown(current, {.enter = slide_in, .leave = slide_out})[...]. See the
// top of this file.
template <detail::shown_source S>
constexpr detail::shown_node<S> shown(const S& state, const detail::shown_options& options = {}) {
  return {&state, options};
}
// The arms as further arguments: crui::shown(current, crui::is<page::home>(home_ui), ...), with the
// transitions in braces before them: crui::shown(current, {.enter = slide_in}, crui::is<...>(...), ...).
template <detail::shown_source S, class... A>
  requires detail::children_given<A...>
constexpr auto shown(const S& state, const detail::shown_options& options, const A&... arms) {
  using value_type = detail::value_of<S>;
  static_assert(detail::shown_problem<value_type, A...>().empty(), detail::shown_problem<value_type, A...>());
  return detail::shown_node<S, A...>{&state, options, {arms...}};
}
template <detail::shown_source S, class... A>
  requires detail::children_given<A...>
constexpr auto shown(const S& state, const A&... arms) {
  using value_type = detail::value_of<S>;
  static_assert(detail::shown_problem<value_type, A...>().empty(), detail::shown_problem<value_type, A...>());
  return detail::shown_node<S, A...>{&state, {}, {arms...}};
}
template <class S>
void shown(const S&, const detail::shown_options& = {}) = delete(
    "crui::shown follows a crui::state or a crui::computed of an enum or a bool: crui::shown(current, ...). "
    "For a number or a text, make a crui::computed of an enum from it.");
template <class S, class... A>
  requires(detail::children_given<A...> && !detail::shown_source<S> && !detail::is_navigator<S>)
void shown(const S&, const A&...) = delete(
    "crui::shown follows a crui::state or a crui::computed of an enum or a bool: crui::shown(current, ...). "
    "For a number or a text, make a crui::computed of an enum from it.");

// Shows `tree` while `flag` is true: crui::when(online)[online_ui].
template <detail::shown_source S>
  requires std::same_as<detail::value_of<S>, bool>
constexpr detail::when_node<S> when(const S& flag, const detail::shown_options& options = {}) {
  return {&flag, options};
}
// The tree as the second argument: crui::when(online, online_ui).
template <detail::shown_source S, class T>
  requires std::same_as<detail::value_of<S>, bool> && (tree_node<T> || std::same_as<T, page>)
constexpr auto when(const S& flag, const T& tree) {
  using shows = detail::tree_arm<detail::one_of<true>, T>;
  using hides = detail::tree_arm<detail::one_of<false>, void>;
  return detail::shown_node<S, shows, hides>{&flag, {}, {shows{&tree, {}}, hides{}}};
}
template <class S>
void when(const S&, const detail::shown_options& = {}) = delete(
    "crui::when follows a crui::state or a crui::computed of a bool: crui::when(online, tree).");
template <class S, class T>
void when(const S&, const T&) = delete(
    "crui::when follows a crui::state or a crui::computed of a bool, and shows one tree: crui::when(online, online_ui).");

}  // namespace crui
