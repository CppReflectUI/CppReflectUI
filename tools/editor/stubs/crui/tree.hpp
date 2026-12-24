#pragma once

// Editor stub of crui/tree.hpp: a screen as a constexpr tree, and crui::mount.
//
//   constexpr auto ui = crui::column({.size = {320 * crui::px, 240 * crui::px}})[
//       crui::label({.id = "title", .text = "Speed"}),
//       crui::arc({.id = "speedo", .range = {0, 240}, .value = 120})];
//
//   auto root = crui::mount<ui>(display.screen());
//   root->get<"speedo">().set({.value = 0});

#include <crui/owned.hpp>
#include <crui/props.hpp>
#include <crui/units.hpp>
#include <crui/view.hpp>

#include <cstddef>
#include <expected>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>

namespace crui {

template <detail::fixed W, class... Kids>
struct node;

namespace detail {

template <class T>
inline constexpr bool is_node = false;
template <fixed W, class... Kids>
inline constexpr bool is_node<node<W, Kids...>> = true;

}  // namespace detail

/// The least width and height of what a finger presses, 48 px by default. A program for a dense panel says its own once:
///   template <> inline constexpr auto crui::touch_target<crui::override> = tok.size.target;
template <class = override>
inline constexpr length touch_target = length::px(48);

/// A node of a tree: what crui::button({...})[...] and a part that returns one make. Where a
/// part takes a piece of a tree to put inside its own.
template <class T>
concept tree_node = detail::is_node<std::remove_cvref_t<T>>;

namespace detail {

/// A node that builds no widget of its own, such as crui::each (crui/list.hpp).
template <class T>
inline constexpr bool is_structural = false;

/// What a node takes as a child: a node, or a structural node.
template <class T>
concept tree_child = tree_node<T> || is_structural<std::remove_cvref_t<T>>;

}  // namespace detail

/// One widget of a tree: its id and its children. (The real one also keeps the properties.)
template <detail::fixed W, class... Kids>
struct node {
  static constexpr auto kind = W;
  stub::id_name name{};
  std::tuple<Kids...> kids{};

  /// The children: crui::column()[crui::label(...), crui::arc(...)].
  template <detail::tree_child... K>
    requires(sizeof...(Kids) == 0)
  constexpr node<W, K...> operator[](const K&... k) const {
    return {name, {k...}};
  }

  /// The id of the node, or an empty text.
  constexpr std::string_view id() const { return name.sv(); }
};

namespace stub {

// The ids under a structural node, such as those of a row of crui::each, are not the tree's.
template <class S>
  requires detail::is_structural<S>
constexpr std::string_view kind_with_id(const S&, std::string_view) {
  return {};
}

// The kind of the node of a tree that has the id `id`: "arc". Empty when no node has it.
template <detail::fixed W, class... Kids>
constexpr std::string_view kind_with_id(const node<W, Kids...>& n, std::string_view id) {
  if (!id.empty() && n.id() == id) return W.sv();
  std::string_view found;
  std::apply([&](const auto&... kid) { ((found.empty() ? found = kind_with_id(kid, id) : found), ...); }, n.kids);
  return found;
}

template <const auto& Tree, detail::fixed Name>
inline constexpr std::string_view kind_of_id = kind_with_id(Tree, Name.sv());

/// The tree has a node with this id.
template <const auto& Tree, detail::fixed Name>
concept has_id = !kind_of_id<Tree, Name>.empty();

/// The view of the node with the id Name: crui::view<"arc"> for an arc.
template <const auto& Tree, detail::fixed Name>
using view_of_id =
    view<detail::fixed<kind_of_id<Tree, Name>.size() + 1>{kind_of_id<Tree, Name>.data(), kind_of_id<Tree, Name>.size()}>;

/// What crui::arc is: call it with properties, then its children.
///   crui::arc({.value = 1})      crui::button({...}, crui::label({...}))      crui::box(child, child)
template <detail::fixed W>
struct factory {
  /// A node with these properties. They are in the order of the props: the id, the properties, the styles, the handlers, each alphabetical.
  constexpr node<W> operator()(const props<W>& p = {}) const { return {p.id}; }

  /// A node with these properties and these children: crui::group({...}, crui::label({...})).
  template <detail::tree_child... Kids>
    requires(sizeof...(Kids) > 0)
  constexpr node<W, Kids...> operator()(const props<W>& p, const Kids&... kids) const {
    return {p.id, {kids...}};
  }

  /// A node without properties, with these children: crui::column(crui::label({...})).
  template <detail::tree_child... Kids>
    requires(sizeof...(Kids) > 0)
  constexpr node<W, Kids...> operator()(const Kids&... kids) const {
    return {{}, {kids...}};
  }

  /// A node without properties, with these children.
  template <detail::tree_child... Kids>
  constexpr node<W, Kids...> operator[](const Kids&... kids) const {
    return {{}, {kids...}};
  }
};

}  // namespace stub

/// Any LVGL widget by name: crui::widget<"spinbox">({...}).
template <detail::fixed W>
  requires detail::known_widget<W>
inline constexpr stub::factory<W> widget{};

/// A plain box.
inline constexpr stub::factory<"obj"> box{};
/// A text.
inline constexpr stub::factory<"label"> label{};
/// A button. Its text is a label inside it.
inline constexpr stub::factory<"button"> button{};
/// A ring that shows or sets a value.
inline constexpr stub::factory<"arc"> arc{};
/// A bar that shows a value.
inline constexpr stub::factory<"bar"> bar{};
/// A bar with a knob to drag.
inline constexpr stub::factory<"slider"> slider{};
/// LVGL's switch: `switch` is a C++ keyword.
inline constexpr stub::factory<"switch"> toggle{};
/// A box to tick, with a text.
inline constexpr stub::factory<"checkbox"> checkbox{};
/// A picture: .src = crui::image_file<logo_png>.
inline constexpr stub::factory<"image"> image{};
/// A text to edit.
inline constexpr stub::factory<"textarea"> textarea{};
/// A list that drops down.
inline constexpr stub::factory<"dropdown"> dropdown{};
/// A wheel of choices.
inline constexpr stub::factory<"roller"> roller{};
/// A ring that turns while something is going on.
inline constexpr stub::factory<"spinner"> spinner{};
/// A box with none of the theme's styles that fills its parent. It draws nothing.
inline constexpr stub::factory<"obj"> group{};
/// A box that lays its children out from top to bottom.
inline constexpr stub::factory<"obj"> column{};
/// A box that lays its children out from left to right.
inline constexpr stub::factory<"obj"> row{};

/// Why crui::mount failed.
enum class mount_error {
  out_of_memory,  // LVGL could not create a widget
  not_mounted,    // a crui::mounted made empty, whose mount(parent) has not run
};

/// The widgets built from a tree, and the run-time storage of its nodes. Owns the
/// widgets: they are deleted with this object. It is neither copied nor moved, and
/// carries its own failure: `if (!root) return root.error();`.
template <const auto& Tree>
  requires tree_node<decltype(Tree)>
class mounted {
 public:
  /// Holds no widgets until mount(parent): a constinit global, or a member.
  constexpr mounted() = default;
  /// Builds the widgets of `Tree` under `parent`, here.
  explicit mounted(obj) {}
  mounted(const mounted&) = delete;
  mounted& operator=(const mounted&) = delete;

  /// Builds the widgets of `Tree` under `parent`, in this object's memory, whenever it is not
  /// mounted: never mounted, after unmount(), after a failure, after the parent deleted them.
  std::expected<void, mount_error> mount(obj parent) { __builtin_unreachable(); }
  /// Deletes the widgets: the object is not mounted, as when it was made. For a window that closes.
  void unmount() {}

  /// Whether the widgets were built.
  explicit operator bool() const noexcept { __builtin_unreachable(); }
  /// The same as operator bool, as std::expected names it.
  bool has_value() const noexcept { __builtin_unreachable(); }
  /// Why the widgets were not built.
  mount_error error() const { __builtin_unreachable(); }
  mounted* operator->() { __builtin_unreachable(); }
  const mounted* operator->() const { __builtin_unreachable(); }
  mounted& operator*() { __builtin_unreachable(); }
  const mounted& operator*() const { __builtin_unreachable(); }

  /// The root widget, or an empty view if its parent already deleted it.
  obj root() const { __builtin_unreachable(); }

  /// Gives the widgets to their parent: they now live until the parent is deleted.
  /// Only for a tree that keeps no run-time storage.
  obj detach() { __builtin_unreachable(); }

  /// A typed view of the node with this id: get<"speedo">() is a crui::view<"arc">.
  template <detail::fixed Name>
    requires stub::has_id<Tree, Name>
  stub::view_of_id<Tree, Name> get() const { __builtin_unreachable(); }
};

/// The bytes that crui::mount_in needs for `Tree`. Its alignment is alignof(crui::mounted<Tree>).
template <const auto& Tree>
  requires tree_node<decltype(Tree)>
inline constexpr std::size_t storage_size = sizeof(mounted<Tree>);

/// Builds the widgets of the constexpr tree `Tree` under `parent`, in the caller's
/// variable, and owns them. Check it with `if (!root)`.
template <const auto& Tree>
  requires tree_node<decltype(Tree)>
mounted<Tree> mount(obj parent) { __builtin_unreachable(); }

/// The same, built in memory of the caller's. End it with std::destroy_at.
template <const auto& Tree>
  requires tree_node<decltype(Tree)>
mounted<Tree>& mount_in(std::span<std::byte> memory, obj parent) { __builtin_unreachable(); }

/// Builds the widgets of `Tree` under `parent` and leaves them to it. Returns the
/// root, or an empty view if LVGL had no memory.
template <const auto& Tree>
  requires tree_node<decltype(Tree)>
obj place(obj parent) { __builtin_unreachable(); }

}  // namespace crui
