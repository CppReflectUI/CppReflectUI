#pragma once

// L2: a UI described as a constexpr value, and crui::mount to build it.
//
//   constexpr auto ui = crui::column({.size = {320 * crui::px, 240 * crui::px}},
//       crui::label({.id = "title", .text = "Speed"}),
//       crui::arc({.id = "speedo", .range = {0, 240}, .value = 120}),
//       crui::button({.on_clicked = &reset}, crui::label({.text = "Reset"})));
//
//   auto root = crui::mount<ui>(crui::screen_active());
//   root->get<"speedo">().set({.value = 0});
//
// Properties go in (), in the order of crui::props (the id, the properties, the styles, the
// handlers, each alphabetical); children follow as arguments: crui::column({...}, child, child).
// A node without properties takes its children alone: crui::column(crui::label(...)).
// The tree is read at compile time. Only the calls for the properties that are
// set end up in the program; the tree itself is not stored in it.

#include <crui/detail/contrast.hpp>
#include <crui/detail/glyphs.hpp>
#include <crui/detail/kids.hpp>
#include <crui/detail/touch_size.hpp>
#include <crui/owned.hpp>
#include <crui/props.hpp>
#include <crui/view.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <new>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace crui {

template <detail::fixed W, class... Kids>
struct node;

namespace detail {

template <fixed W, class... Kids>
inline constexpr bool is_node<node<W, Kids...>> = true;
template <fixed W, class... Kids>
inline constexpr bool contrast::holds_text<node<W, Kids...>> = contrast::node_holds_text<W, Kids...>;

}  // namespace detail

// A node of a tree: what crui::button({...}, child) and a part that returns one make. Where a
// part takes a piece of a tree to put inside its own.
template <class T>
concept tree_node = detail::is_node<std::remove_cvref_t<T>>;

namespace detail {

// A node that builds no widget of its own but decides which widgets its parent gets, such
// as crui::each (crui/list.hpp). Such a type has a static `build<Tree, Path...>(parent, state)`.
template <class T>
inline constexpr bool is_structural = false;

// A structural node that must be the only child of its widget, such as crui::shown: what it
// shows is all the widget holds.
template <class T>
inline constexpr bool sole_child = false;

// Whether the children K obey sole_child.
template <class... K>
inline constexpr bool sole_child_alone = !(sole_child<K> || ...) || sizeof...(K) == 1;

// What a node takes as a child: a node, or a structural node.
template <class T>
concept tree_child = tree_node<T> || is_structural<std::remove_cvref_t<T>>;

// A call that names at least one child, after the properties or alone. Its fallbacks below
// take the calls where one of them is no child, so that no call matches both.
template <class... A>
concept children_given = sizeof...(A) > 0;

// The widgets that crui::for_each made, not yet the children of a parent: the parent's
// operator[] takes each of them in turn into its own children (see splice).
template <class... Nodes>
struct repeated {
  kids<Nodes...> items;
};

template <class T>
inline constexpr bool is_repeated = false;
template <class... Nodes>
inline constexpr bool is_repeated<repeated<Nodes...>> = true;

// What a parent takes in []: a child, or the widgets of a repetition.
template <class T>
concept tree_kid = tree_child<T> || is_repeated<std::remove_cvref_t<T>>;

// Every argument is a child.
template <class... A>
concept all_kids = (tree_kid<A> && ...);

// References to the children that a value gives its parent: itself, or each widget of a
// repetition.
template <class K>
constexpr std::tuple<const K&> kid_refs(const K& k) {
  return {k};
}
template <class... Nodes>
constexpr std::tuple<const Nodes&...> kid_refs(const repeated<Nodes...>& r) {
  return [&]<std::size_t... I>(std::index_sequence<I...>) {
    return std::tuple<const Nodes&...>{kid<I>(r.items)...};
  }(std::index_sequence_for<Nodes...>{});
}

// The node `self` (which has no children) with the children `k`, each repetition among
// them replaced by its widgets.
template <class Node, class... K>
constexpr auto splice(const Node& self, const K&... k) {
  return std::apply(
      [&](const auto&... flat) {
        static_assert((std::size_t{0} + ... + std::size_t{is_structural<std::remove_cvref_t<decltype(flat)>>}) <= 1,
                      "crui: a widget holds at most one crui::each. Put each one in a widget of its own: "
                      "crui::column(crui::each(a, &row::id, row)), crui::column(crui::each(b, &row::id, row)).");
        static_assert(sole_child_alone<std::remove_cvref_t<decltype(flat)>...>,
                      "crui: crui::shown is the only child of its widget. Give it a widget of its own: "
                      "crui::group({...}, crui::shown(page, arms...)).");
        return node<Node::kind, std::remove_cvref_t<decltype(flat)>...>{
            self.p, kids<std::remove_cvref_t<decltype(flat)>...>{flat...}, self.how};
      },
      std::tuple_cat(kid_refs(k)...));
}

}  // namespace detail

namespace detail {

// What every way of giving a widget its children checks.
template <class... K>
constexpr void check_children() {
  // Its rows are the widget's children from a fixed place on.
  static_assert((std::size_t{0} + ... + std::size_t{is_structural<K>}) <= 1,
                "crui: a widget holds at most one crui::each. Put each one in a widget of its own: "
                "crui::column(crui::each(a, &row::id, row)), crui::column(crui::each(b, &row::id, row)).");
  static_assert(sole_child_alone<K...>,
                "crui: crui::shown is the only child of its widget. Give it a widget of its own: "
                "crui::group({...}, crui::shown(page, arms...)).");
}

}  // namespace detail

// One widget of a tree: its properties and its children.
template <detail::fixed W, class... Kids>
struct node {
  static constexpr auto kind = W;
  detail::kept<W> p{};  // what props<W> gave it: see detail::kept_of
  detail::kids<Kids...> kids{};
  detail::start how{};  // what the factory starts it with: see crui::group

  // The children: crui::column()[crui::label(...), crui::arc(...)].
  template <detail::tree_child... K>
    requires(sizeof...(Kids) == 0)
  constexpr node<W, K...> operator[](const K&... k) const {
    detail::check_children<K...>();
    return {p, {k...}, how};
  }

  // The same with crui::for_each among the children: its widgets become children of this one,
  // in their place.
  template <detail::tree_kid... K>
    requires(sizeof...(Kids) == 0 && (detail::is_repeated<K> || ...))
  constexpr auto operator[](const K&... k) const {
    return detail::splice(*this, k...);
  }

  constexpr std::string_view id() const {
    return p.id.set ? std::string_view{p.id.v.v0} : std::string_view{};
  }
};

namespace detail {

// The functions below must not name node<"arc"> directly: that would generate
// the property struct of every listed widget in every file that includes this.
template <fixed W, class D>
constexpr node<W> make_node(const lazy_props<W, D>& p) {
  return {keep<W, D>(p)};
}

// The calls of every factory, in one class that is no template: the compiler reads them once,
// not once for each kind of widget. A factory names its props as `props_kind` and its start as
// `starts_with`. Two templates and no constrained overloads, so that a call of the common
// shape, crui::label({...}), has two candidates to try: each one more cost every node of a file.
struct takes_children {
  // The properties, then the children: crui::arc({.value = 1}), crui::button({...}, crui::label({...})).
  template <class D = void, class Self, class... Kids>
  constexpr auto operator()(this const Self& self, const lazy_props<Self::props_kind, D>& p = {},
                            const Kids&... kids) {
    if constexpr (sizeof...(Kids) == 0) {
      if constexpr (Self::starts_with == start{}) {
        return make_node<Self::props_kind, D>(p);
      } else {
        auto n = make_node<Self::props_kind, D>(p);
        n.how = Self::starts_with;
        return n;
      }
    } else if constexpr (!all_kids<Kids...>) {
      static_assert(false,
                    "crui: after the properties come the children, each a widget or a crui::each, crui::shown, "
                    "crui::when or crui::for_each: crui::group({...}, crui::label({...}), crui::button({...})).");
    } else if constexpr ((is_repeated<Kids> || ...)) {
      return splice(self.template operator()<D>(p), kids...);
    } else {
      // Built in place, as one step: a call that returned the node without children
      // would copy its properties once more in constant evaluation.
      check_children<Kids...>();
      return node<Self::props_kind, Kids...>{keep<Self::props_kind, D>(p), {kids...}, Self::starts_with};
    }
  }

  // The children alone: crui::column(crui::label({...}), crui::arc({...})).
  template <class Self, class First, class... Rest>
  constexpr auto operator()(this const Self& self, const First& first, const Rest&... rest) {
    static_assert(all_kids<First, Rest...>,
                  "crui: after the properties come the children, each a widget or a crui::each, crui::shown, "
                  "crui::when or crui::for_each: crui::group({...}, crui::label({...}), crui::button({...})).");
    return self.template operator()<std::void_t<First, Rest...>>({}, first, rest...);
  }
};

// What crui::arc is: call it with properties, then its children.
//   crui::arc({.value = 1})      crui::button({...}, crui::label({...}))      crui::box(child, child)
// Indexing with the children, crui::button({...})[crui::label({...})], builds the same node.
template <fixed W>
struct factory : takes_children {
  static constexpr auto props_kind = W;
  static constexpr start starts_with{};

  template <tree_kid... Kids>
  constexpr auto operator[](const Kids&... kids) const {
    return (*this)()[kids...];
  }
};

// crui::group, crui::row and crui::column: a box that starts with the start style of S.
// crui::group has none of the theme's styles (no background, border, padding or scrollbars) and
// fills its parent; it groups widgets without drawing anything itself. crui::row and crui::column are
// flex containers. The node's own properties and its looks beat the start: see start_style.
template <start S>
struct start_factory : takes_children {
  static constexpr fixed props_kind = "obj";
  static constexpr start starts_with = S;

  // The call names a type that depends on Kids. A plain (*this)() does not depend on
  // anything, so the compiler would work it out, and generate props<"obj">, while it
  // reads this header.
  template <tree_kid... Kids>
  constexpr auto operator[](const Kids&... kids) const {
    return this->operator()<std::void_t<Kids...>>()[kids...];
  }
};

}  // namespace detail

// Any LVGL widget by name: crui::widget<"spinbox">({...}).
template <detail::fixed W>
inline constexpr detail::factory<W> widget{};

// Short names for the common widgets. C++ cannot generate these names, so this
// list is written by hand; crui::widget<"..."> reaches every other widget.
inline constexpr detail::factory<"obj"> box{};
inline constexpr detail::factory<"label"> label{};
inline constexpr detail::factory<"button"> button{};
inline constexpr detail::factory<"arc"> arc{};
inline constexpr detail::factory<"bar"> bar{};
inline constexpr detail::factory<"slider"> slider{};
inline constexpr detail::factory<"switch"> toggle{};
inline constexpr detail::factory<"checkbox"> checkbox{};
inline constexpr detail::factory<"image"> image{};
inline constexpr detail::factory<"textarea"> textarea{};
inline constexpr detail::factory<"dropdown"> dropdown{};
inline constexpr detail::factory<"roller"> roller{};
inline constexpr detail::factory<"spinner"> spinner{};
inline constexpr detail::start_factory<detail::start::group> group{};
inline constexpr detail::start_factory<detail::start::column> column{};
inline constexpr detail::start_factory<detail::start::row> row{};

// ---- compile-time facts about a tree ----------------------------------------

namespace detail {

struct id_entry {
  std::string_view name;
  std::meta::info view;  // the view<...> type of the node
};

// The ids under a structural node belong to what it builds, such as one row of crui::each:
// they are not ids of the tree.
template <class S>
  requires is_structural<S>
consteval void collect(std::vector<id_entry>&, const S&) {}

template <fixed W, class... Kids>
consteval void collect(std::vector<id_entry>& out, const node<W, Kids...>& n) {
  if (!n.id().empty()) out.push_back({n.id(), ^^view<W>});
  template for (constexpr auto k : kid_members<kids<Kids...>>) collect(out, n.kids.[:k:]);
}

// The ids of a tree, in the order mount meets them.
template <const auto& Tree>
consteval std::vector<id_entry> ids_of() {
  std::vector<id_entry> out;
  collect(out, Tree);
  for (std::size_t i = 0; i < out.size(); ++i)
    for (std::size_t j = i + 1; j < out.size(); ++j)
      if (out[i].name == out[j].name)
        fail("crui: the id '" + str(out[i].name) +
                           "' is used twice in one tree. Ids must be unique.");
  return out;
}

template <const auto& Tree>
inline constexpr std::size_t id_count = ids_of<Tree>().size();

template <const auto& Tree>
consteval std::size_t id_index(std::string_view name) {
  const auto ids = ids_of<Tree>();
  std::string valid;
  for (std::size_t i = 0; i < ids.size(); ++i) {
    if (ids[i].name == name) return i;
    if (!valid.empty()) valid += ", ";
    valid += ids[i].name;
  }
  fail("crui: the tree has no id '" + str(name) + "'. Its ids: " +
                     (valid.empty() ? str("none") : valid) + ".");
}

template <const auto& Tree>
consteval std::meta::info id_view(std::string_view name) {
  return ids_of<Tree>()[id_index<Tree>(name)].view;
}

// ---- building ---------------------------------------------------------------

// A flag that says nothing went: what a build reads when nobody can delete what it builds.
inline constexpr bool nothing_gone = false;

// Making a widget and setting a property may run a handler of the program (a parent hears of
// a new child, a text area of its text), and the handler may delete what is being built. The
// one who starts a build says where that is written: `flag` is true from then on, and the
// build touches no widget afterwards. `root_cb`, when given, is added to the first
// widget built as its delete handler, before anything can run a handler.
struct build_state {
  lv_obj_t** next_id;
  bool ok = true;
  void* storage = nullptr;  // the run-time storage of the node being built, if it keeps any
  const bool* flag = &nothing_gone;
  lv_event_cb_t root_cb = nullptr;
  void* root_context = nullptr;
  bool watched = false;  // root_cb is on the first widget

  bool gone() const noexcept { return *flag; }
  // Whether the build goes on: LVGL had memory so far, and nothing was deleted under it.
  bool live() const noexcept { return ok && !gone(); }
};

template <class T>
inline constexpr std::size_t kid_count = 0;
template <fixed W, class... Kids>
inline constexpr std::size_t kid_count<node<W, Kids...>> = sizeof...(Kids);

// The node of the tree `root` reached by taking child number Path[0], then child
// number Path[1] of that, and so on.
template <class Node>
constexpr const Node& descend(const Node& n) {
  return n;
}
template <std::size_t First, std::size_t... Rest, class Node>
constexpr const auto& descend(const Node& n) {
  return descend<Rest...>(kid<First>(n.kids));
}

// ---- run-time storage -------------------------------------------------------
//
// A node kind that keeps data while its widgets exist says so in its own type, with a
// nested template that the tree's position fills in:
//
//   struct my_kind {
//     template <const auto& Tree, std::size_t... Path>
//     struct storage { crui::detail::watch_node watcher; int shown = -1; };
//     template <const auto& Tree, std::size_t... Path>
//     static lv_obj_t* build(lv_obj_t* parent, build_state& st);  // storage_of<Tree, Path...>(st)
//   };
//
// The storage of a tree is one plain object made from these, sized by the compiler: a
// member s<k> for child number k of each widget that has storage below it. crui::mounted
// holds it, so CppReflectUI allocates nothing for it. It is value-initialised before the
// widgets are built, and destroyed while they all still exist: a storage destructor lets
// go of what the node holds, and never deletes a widget.

// Whether the kind K declares a member named `storage`.
template <class K>
consteval bool declares_storage() {
  for (auto m : std::meta::members_of(^^K, std::meta::access_context::unchecked()))
    if (std::meta::has_identifier(m) && std::meta::identifier_of(m) == "storage") return true;
  return false;
}

template <class N>
consteval bool keeps_storage() {
  if constexpr (is_structural<N>)
    return declares_storage<N>();
  else
    return false;
}

// Whether the node type N, or a node below it, keeps run-time storage. Asked once per type,
// so that a tree of plain widgets costs one look at each type of node.
template <class N>
inline constexpr bool any_storage = keeps_storage<N>();
template <fixed W, class... Kids>
inline constexpr bool any_storage<node<W, Kids...>> = (false || ... || any_storage<Kids>);

// What the storage of a kind must be: made from nothing, and ended without an error.
template <class K, const auto& Tree, std::size_t... Path>
concept storage_kind = requires { typename K::template storage<Tree, Path...>; } &&
                       std::default_initializable<typename K::template storage<Tree, Path...>> &&
                       std::is_nothrow_destructible_v<typename K::template storage<Tree, Path...>>;

template <const auto& Tree, std::size_t... Path>
struct storage_of_node;

// The run-time storage of the node of `Tree` at Path.
template <const auto& Tree, std::size_t... Path>
using storage_t = typename storage_of_node<Tree, Path...>::type;

// The members of a widget's storage: s<k> for each child k that keeps storage.
template <const auto& Tree, std::size_t... Path>
consteval std::vector<std::meta::info> storage_members() {
  using node_type = std::remove_cvref_t<decltype(descend<Path...>(Tree))>;
  std::vector<std::meta::info> specs;
  template for (constexpr auto k : indices<kid_count<node_type>>) {
    if constexpr (any_storage<std::remove_cvref_t<decltype(descend<Path..., k>(Tree))>>)
      specs.push_back(std::meta::data_member_spec(^^storage_t<Tree, Path..., k>, {.name = "s" + decimal(k)}));
  }
  return specs;
}

template <const auto& Tree, std::size_t... Path>
struct widget_storage {
  struct type;
  consteval { std::meta::define_aggregate(^^type, storage_members<Tree, Path...>()); }
};

template <class K, const auto& Tree, std::size_t... Path>
consteval std::meta::info kind_storage() {
  if constexpr (storage_kind<K, Tree, Path...>) {
    return ^^typename K::template storage<Tree, Path...>;
  } else {
    static_assert(false,
                  "crui: a node kind with a member `storage` declares it as "
                  "`template <const auto& Tree, std::size_t... Path> struct storage { ... };`, "
                  "default-constructible and with a destructor that does not throw.");
    return ^^void;
  }
}

template <const auto& Tree, std::size_t... Path>
struct storage_of_node {
  using node_type = std::remove_cvref_t<decltype(descend<Path...>(Tree))>;
  static consteval std::meta::info find() {
    if constexpr (is_structural<node_type>)
      return kind_storage<node_type, Tree, Path...>();
    else
      return ^^typename widget_storage<Tree, Path...>::type;
  }
  using type = [:find():];
};

// The storage of the empty tree: a tree whose nodes keep nothing.
struct no_storage {};

template <const auto& Tree>
using tree_storage = std::conditional_t<any_storage<std::remove_cvref_t<decltype(Tree)>>,
                                        storage_t<Tree>, no_storage>;

// Where the storage of child K of the widget at Path lies in the widget's storage.
template <const auto& Tree, std::size_t K, std::size_t... Path>
consteval std::size_t locate() {
  for (auto m : std::meta::nonstatic_data_members_of(^^storage_t<Tree, Path...>,
                                                    std::meta::access_context::unchecked()))
    if (std::meta::identifier_of(m) == "s" + decimal(K)) return static_cast<std::size_t>(std::meta::offset_of(m).bytes);
  fail("crui: internal: no storage for child " + decimal(K));
}

// The storage of the node being built: what a kind's `build` uses.
template <const auto& Tree, std::size_t... Path>
storage_t<Tree, Path...>& storage_of(const build_state& st) {
  return *static_cast<storage_t<Tree, Path...>*>(st.storage);
}

// Whether a structural node lies on the way from `n` down the path Path, such as the
// crui::each whose row template holds the node at the end of it.
template <class Node>
consteval bool structural_above(const Node&) {
  return false;
}
template <std::size_t First, std::size_t... Rest, class Node>
consteval bool structural_above(const Node& n) {
  if constexpr (is_structural<Node>)
    return true;
  else
    return structural_above<Rest...>(kid<First>(n.kids));
}

// Names one style of one node of a tree, for add_const_style.
template <const auto& Tree, std::size_t Member, std::size_t... Path>
struct style_at {
  static constexpr const auto& get() {
    const auto& n = descend<Path...>(Tree);
    using node_type = std::remove_cvref_t<decltype(n)>;
    return n.p.[:members_of_kept<node_type::kind>[Member]:].value;
  }
};

// The numbers of the members of props<W> that the node `n` sets, in the order of their setters:
// that of the props, unless setter_order.hpp says otherwise for the widget.
template <fixed W, class... Kids>
consteval std::vector<std::size_t> set_members_of(const node<W, Kids...>& n) {
  std::vector<std::size_t> out;
  template for (constexpr auto i : indices<members_of_kept<W>.size()>) {
    if (is_set(n.p.[:members_of_kept<W>[i]:])) out.push_back(i);
  }
  if constexpr (has_setter_rule<W>) return in_setter_order<W>(out, members_of_kept<W>);
  else return out;
}

// The same for the node of `Tree` at `Path`. They are found in one constant
// evaluation, and apply_node visits only these: a question to the compiler for each
// of the 160 members of each node is what made a large tree slow to mount.
template <const auto& Tree, std::size_t... Path>
inline constexpr std::span<const std::size_t> set_members =
    std::define_static_array(set_members_of(descend<Path...>(Tree)));

// A state of an enum follows member Member of the node of `Tree` at Path, the choice of its
// options. The options are the node's own, and must come from the same enum.
template <const auto& Tree, std::size_t Member, std::size_t... Path>
void follow_enum_choice(lv_obj_t* w) {
  constexpr const auto& N = descend<Path...>(Tree);
  constexpr auto W = std::remove_cvref_t<decltype(N)>::kind;
  if constexpr (option_member<W> >= members_of_kept<W>.size() || binder<targets<W>[Member]> == std::meta::info{}) {
    static_assert(false,
                  "crui: a state of an enum follows only the choice of a dropdown or a roller: "
                  ".selected = crui::bind(state), beside .options = crui::options_of<the same enum>.");
  } else {
    constexpr const auto& given = N.p.[:members_of_kept<W>[option_member<W>]:];
    constexpr const auto& chosen = N.p.[:members_of_kept<W>[Member]:];
    constexpr bool checked = (check_enum_choice(given.set, given.v.v0, chosen.bound_format), true);
    static_assert(checked);
    // Its own storage: the address of the tree's would keep the whole tree in the program.
    static constexpr option_list options = given.v.v0;
    static constexpr enum_link link{chosen.bound, chosen.bound_ops, &options};
    bind_choice<W, Member>(w, link);
  }
}

// Applies the properties of one node of `Tree` to its widget `w`. False when LVGL's heap had no
// room for one of its styles.
// A node is named by the root and an index path, never by a reference to the node
// itself: see the note above const_count in style.hpp.
template <const auto& Tree, std::size_t... Path>
bool apply_node(lv_obj_t* w, const build_state& st) {
  constexpr const auto& N = descend<Path...>(Tree);
  [[maybe_unused]] constexpr auto W = std::remove_cvref_t<decltype(N)>::kind;
  bool styled = true;

  template for (constexpr auto i : set_members<Tree, Path...>) {
    if (st.gone()) return styled;  // the property before ran a handler that deleted the widget
    constexpr auto m = members_of_kept<W>[i];
    if constexpr (is_maybe<std::remove_cvref_t<decltype(N.p.[:m:])>>) {
      styled = add_const_style<style_at<Tree, i, Path...>, selector_of<targets<W>[i]>()>(w) && styled;
    } else {
      constexpr auto a = N.p.[:m:];  // a constant: the tree itself is not kept
      if constexpr (a.follows == follows_row_field) {
        // crui::each sets it with the row's value, after the row is built.
        static_assert(structural_above<Path...>(Tree),
                      "crui: crui::bind(&T::field) follows a field of a row, and this node is not "
                      "in a row. Use it in the row template of crui::each: "
                      "crui::each(tracks, &track::id, crui::label({.text = crui::bind(&track::title)})).");
      } else if constexpr (a.follows == follows_choice) {
        follow_enum_choice<Tree, i, Path...>(w);
      } else {
        static_assert(a.follows == follows_nothing || bindable<W, i>(),
                      "crui: this property cannot follow a state. LVGL has no bind function "
                      "for it and it takes more than one value.");
        apply_tree_member<W, i, a.follows == follows_nothing>(w, a);
      }
    }
  }
  return styled;
}

template <const auto& Tree, std::size_t... Path>
lv_obj_t* build_widget(lv_obj_t* parent, build_state& st);

// Builds one node of the constexpr tree `Tree` under `parent`, with its children. A
// structural node builds what it decides on.
template <const auto& Tree, std::size_t... Path>
lv_obj_t* build(lv_obj_t* parent, build_state& st) {
  using node_type = std::remove_cvref_t<decltype(descend<Path...>(Tree))>;
  if constexpr (is_structural<node_type>)
    return node_type::template build<Tree, Path...>(parent, st);
  else
    return build_widget<Tree, Path...>(parent, st);
}

// Gives a widget what its factory starts it with: crui::group drops the theme's styles first.
// False when LVGL's heap had no room for the start.
template <start S>
bool start_widget(lv_obj_t* o) {
  if constexpr (S == start::group) lv_obj_remove_style_all(o);
  if constexpr (S == start::plain)
    return true;
  else
    return add_style(o, start_style<S>, LV_PART_MAIN);
}

// The first widget of a build tells the one who started it of its deletion. False when LVGL had
// no memory for that.
inline bool watch_root(lv_obj_t* w, build_state& st) {
  const lv_event_cb_t tell = std::exchange(st.root_cb, nullptr);
  if (tell == nullptr) return true;
  st.watched = lv_obj_add_event_cb(w, tell, LV_EVENT_DELETE, st.root_context) != nullptr;
  return st.watched;
}

// A handler of a click or a press, by its name: on_clicked, on_long_pressed.
consteval bool for_a_press(std::string_view name) {
  return has_prefix(name, "on_"sv) && (name.contains("click"sv) || name.contains("press"sv));
}

// What a group says to keep a press for itself: a handler, whether it is clickable, how it scrolls.
consteval bool keeps_a_press(std::string_view name) {
  return has_prefix(name, "on_"sv) || name == "clickable"sv || has_prefix(name, "scroll"sv);
}

// Whether the node of `Tree` at Path sets a property whose name `wanted` takes.
template <const auto& Tree, std::size_t... Path>
consteval bool sets_one(bool (*wanted)(std::string_view)) {
  constexpr auto W = std::remove_cvref_t<decltype(descend<Path...>(Tree))>::kind;
  for (const std::size_t i : set_members<Tree, Path...>)
    if (wanted(std::meta::identifier_of(members_of_kept<W>[i]))) return true;
  return false;
}

// A widget that a finger presses for what it does: a button, or one with a handler of a click or a press.
template <const auto& Tree, std::size_t... Path>
consteval bool pressed_for_itself() {
  using node_type = std::remove_cvref_t<decltype(descend<Path...>(Tree))>;
  if constexpr (is_structural<node_type>) return false;
  else return node_type::kind.sv() == "button"sv || sets_one<Tree, Path...>(&for_a_press);
}

template <const auto& Tree, std::size_t... Path>
inline constexpr bool takes_presses = pressed_for_itself<Tree, Path...>();

// Whether a node above the one at Path, in its tree, is pressed for itself.
template <const auto& Tree, std::size_t... Path>
struct pressed_above {
  template <std::size_t... First>
  static consteval bool at(std::index_sequence<First...>) {
    return takes_presses<Tree, Path...[First]...>;
  }
  template <std::size_t... Length>
  static consteval bool some(std::index_sequence<Length...>) {
    return (at(std::make_index_sequence<Length>{}) || ...);
  }
  static constexpr bool value = some(std::make_index_sequence<sizeof...(Path)>{});
};

// A crui::group, crui::row or crui::column inside a widget that is pressed for itself hands the press to
// it: LVGL makes every object clickable, and the box around a button's text would take the finger. It
// keeps the press when it says so: a handler, .clickable, a scroll property, or an id, by which a task
// may wait on it.
template <const auto& Tree, std::size_t... Path>
consteval bool hands_the_press_on() {
  if constexpr (!descend<Path...>(Tree).id().empty()) return false;
  else if constexpr (!pressed_above<Tree, Path...>::value) return false;
  else return !sets_one<Tree, Path...>(&keeps_a_press);
}

// The start of a node's widget, then its own properties. False when LVGL's heap had no room for
// a style. The root of a tree is watched first, before anything can run a handler.
template <const auto& Tree, std::size_t... Path>
bool style_widget(lv_obj_t* o, build_state& st) {
  if constexpr (sizeof...(Path) == 0) {
    if (!watch_root(o, st)) return false;
  }
  if (!start_widget<descend<Path...>(Tree).how>(o)) return false;
  if constexpr (descend<Path...>(Tree).how != start::plain) {
    if constexpr (hands_the_press_on<Tree, Path...>()) lv_obj_set_clickable(o, false);
  }
  return apply_node<Tree, Path...>(o, st);
}

template <const auto& Tree, std::size_t... Path>
lv_obj_t* build_widget(lv_obj_t* parent, build_state& st) {
  constexpr const auto& N = descend<Path...>(Tree);
  using node_type = std::remove_cvref_t<decltype(N)>;

  auto w = view<node_type::kind>::create(obj{parent});
  if (!w) {
    st.ok = false;
    return nullptr;
  }
  if constexpr (!N.id().empty()) *st.next_id++ = w.raw();
  // A widget without room for its styles is not built on: the mount fails, and its root takes
  // the widget along.
  st.ok = style_widget<Tree, Path...>(w.raw(), st);

  template for (constexpr auto i : indices<kid_count<node_type>>) {
    if constexpr (any_storage<std::remove_cvref_t<decltype(descend<Path..., i>(Tree))>>) {
      void* own = st.storage;
      st.storage = static_cast<std::byte*>(own) + locate<Tree, i, Path...>();
      if (st.live()) build<Tree, Path..., i>(w.raw(), st);
      st.storage = own;
    } else {
      if (st.live()) build<Tree, Path..., i>(w.raw(), st);
    }
  }
  return w.raw();  // not to be touched if st.gone()
}

// The storage of a tree inside the object that holds it: alive from the start of a mount
// until the root is deleted. A tree that keeps nothing holds nothing.
template <class S>
class storage_place {
  struct none {};
  union {
    none none_{};  // active until start(), so that a constinit holder is constant
    S value_;
  };

 public:
  constexpr storage_place() {}
  storage_place(const storage_place&) = delete;
  storage_place& operator=(const storage_place&) = delete;
  constexpr ~storage_place() {}

  // Written out: std::construct_at is in <memory>, which would cost every file of a program.
  void* start() { return ::new (static_cast<void*>(&value_)) S(); }
  void end() noexcept { value_.~S(); }
};

template <>
class storage_place<no_storage> {
 public:
  constexpr storage_place() = default;
  storage_place(const storage_place&) = delete;
  storage_place& operator=(const storage_place&) = delete;

  void* start() { return nullptr; }
  void end() noexcept {}
};

}  // namespace detail

// ---- the mounted tree -------------------------------------------------------

enum class mount_error {
  out_of_memory,  // LVGL could not create a widget
  not_mounted,    // a crui::mounted made empty, whose mount(parent) has not run
};

// The widgets built from a tree, and the run-time storage of its nodes. Owns the
// widgets: they are deleted with this object.
//
// It is neither copied nor moved: LVGL's handler on the root, and what the nodes keep,
// point into it.
// It is built where it lives, and carries its own failure in the shape of std::expected:
//   auto root = crui::mount<ui>(display.screen());   // on the stack, built in place
//   if (!root.has_value()) return root.error();    // or: if (!root)
//   root->get<"title">().set({.text = "Ready"});
//
//   constinit crui::mounted<ui> page;               // a global, mounted later
//   if (!page.mount(display.screen())) ...
//   page.unmount();                               // the window closes; mount again later
//
// sizeof and alignof are constants: crui::mount_in builds one in memory of the caller's.
namespace detail {
struct mounted_access;
struct checked_where_it_stands {};
}

template <const auto& Tree>
  requires tree_node<decltype(Tree)>
class mounted {
  friend struct detail::mounted_access;

  lv_obj_t* root_ = nullptr;
  mount_error error_ = mount_error::not_mounted;
  bool gone_ = true;  // not mounted: never built, or deleted since
  std::array<lv_obj_t*, detail::id_count<Tree>> ids_{};
  [[no_unique_address]] detail::storage_place<detail::tree_storage<Tree>> storage_;

  static constexpr bool keeps_storage = detail::any_storage<std::remove_cvref_t<decltype(Tree)>>;

  // The one way a mounted tree ends: the storage ends while every widget of the tree still
  // exists, and the object is not mounted again, ready for mount(parent) in the same memory.
  void end() noexcept {
    storage_.end();
    root_ = nullptr;
    gone_ = true;
    error_ = mount_error::not_mounted;
  }

  // LVGL deletes the root: from unmount(), from the destructor, or from outside, also while
  // the tree is still being built.
  static void root_deleted(lv_event_t* e) { static_cast<mounted*>(lv_event_get_user_data(e))->end(); }

  // Every text of the tree can be read, in the look of the display (docs/contrast.md), its font can draw it
  // (docs/glyphs.md), and what a finger presses is large enough (docs/touch-size.md).
  static void check_tree(obj parent) {
    static_assert(detail::touch::too_small<Tree>.empty(), detail::touch::too_small<Tree>);
    static_assert(detail::glyphs::undrawn<Tree>.empty(), detail::glyphs::undrawn<Tree>);
    static_assert(detail::contrast::unreadable<Tree>.empty(), detail::contrast::unreadable<Tree>);
    contract_assert(detail::contrast::was_checked_with_the_look_of<Tree>(parent.raw()) &&
                    "the display has another theme than the one the text was checked with: name it in crui::display_themes");
  }

  // A page of crui::shown in the file of the tree that shows it: it was checked there, where it stands.
  mounted(obj parent, detail::checked_where_it_stands) { (void)build(parent); }

  // The root gets its delete handler as soon as it exists, and `gone_` is false from before
  // the build: a handler of the program that deletes the root while the tree is built ends the
  // storage with the widgets still there, as any deletion does, and the build reads in
  // `gone_` that it must touch nothing more. The mount has then not happened (not_mounted).
  std::expected<void, mount_error> build(obj parent) {
    gone_ = false;
    detail::build_state st{.next_id = ids_.data(),
                           .storage = storage_.start(),
                           .flag = &gone_,
                           .root_cb = &root_deleted,
                           .root_context = this};
    lv_obj_t* root = detail::build<Tree>(parent.raw(), st);
    if (gone_) return std::unexpected(error_);  // deleted while it was built: end() has run
    if (st.ok && root != nullptr) {
      root_ = root;
      return {};
    }
    // Without memory: first the storage, then a half-built tree. A root with its handler does
    // both when it is deleted.
    if (!st.watched) end();
    if (root != nullptr) lv_obj_delete(root);
    error_ = mount_error::out_of_memory;
    return std::unexpected(error_);
  }

 public:
  // Holds no widgets until mount(parent): a constinit global, or a member.
  constexpr mounted() = default;

  // Builds the widgets of `Tree` under `parent`, here. Check the result with operator bool.
  explicit mounted(obj parent)
    pre(parent.raw() != nullptr)
  {
    check_tree(parent);
    (void)build(parent);
  }

  mounted(const mounted&) = delete;
  mounted& operator=(const mounted&) = delete;

  ~mounted() {
    if (root_ != nullptr) lv_obj_delete(root_);  // root_deleted ends the storage
  }

  // Builds the widgets of `Tree` under `parent`, in this object's own memory: when it was
  // never mounted, after unmount(), after a failed mount, or after the parent deleted the
  // widgets. CppReflectUI allocates nothing for it.
  std::expected<void, mount_error> mount(obj parent)
    pre(parent.raw() != nullptr)
    pre(gone_)
  {
    check_tree(parent);
    return build(parent);
  }

  // Deletes the widgets and ends the storage: the object is not mounted, as when it was
  // made. For the end of a root's life, such as a window that closes.
  void unmount()
    pre(!gone_)
    pre(root_ != nullptr)  // not from a handler that runs while the tree is being built
  {
    lv_obj_delete(root_);  // root_deleted ends it
  }

  // Whether the widgets are mounted: built, and not deleted since.
  explicit operator bool() const noexcept { return !gone_; }
  bool has_value() const noexcept { return !gone_; }

  // Why the widgets are not mounted: not_mounted, or the failure of the last mount.
  mount_error error() const
    pre(gone_)
  {
    return error_;
  }

  // Shaped like std::expected, so that root->get<"id">() reads as before.
  mounted* operator->()
    pre(!gone_)
  {
    return this;
  }
  const mounted* operator->() const
    pre(!gone_)
  {
    return this;
  }
  mounted& operator*()
    pre(!gone_)
  {
    return *this;
  }
  const mounted& operator*() const
    pre(!gone_)
  {
    return *this;
  }

  // The root widget, or an empty view when the tree is not mounted.
  obj root() const { return obj{root_}; }

  // Gives the widgets to their parent: they now live until the parent is deleted,
  // as widgets made with LVGL's C API do. Returns the root.
  obj detach()
    requires(!keeps_storage)
  {
    lv_obj_t* root = root_;
    if (root != nullptr) lv_obj_remove_event_cb_with_user_data(root, &root_deleted, this);
    end();
    return obj{root};
  }
  obj detach() = delete(
      "crui: this tree keeps run-time storage inside its crui::mounted, so its widgets cannot "
      "outlive it. Keep the crui::mounted as long as the widgets are shown.");

  // A typed view of the node with this id.
  template <detail::fixed Name>
  auto get() const {
    // A check in the body, not pre(): GCC 16.2 crashes on pre() with a deduced return type.
    contract_assert(root_ != nullptr && "the tree is not mounted");
    using view_type = typename[:detail::id_view<Tree>(Name.sv()):];
    return view_type{ids_[detail::id_index<Tree>(Name.sv())]};
  }
};

namespace detail {

struct mounted_access {
  // Builds a page whose text the tree around it answers for.
  template <const auto& Tree>
  static mounted<Tree>* build_page(void* memory, obj parent) {
    return ::new (memory) mounted<Tree>(parent, checked_where_it_stands{});
  }

  // Ends `m` without deleting its widgets, which LVGL deletes next with a parent being deleted:
  // what the storage of a scope (an arm of crui::shown) does when its own tree ends.
  template <const auto& Tree>
  static void abandon(mounted<Tree>& m) noexcept {
    if (m.root_ == nullptr) return;
    lv_obj_remove_event_cb_with_user_data(m.root_, &mounted<Tree>::root_deleted, &m);
    m.end();
  }
};

}  // namespace detail

// The bytes that crui::mount_in needs for `Tree`: sizeof(crui::mounted<Tree>), a constant.
// Its alignment is alignof(crui::mounted<Tree>).
template <const auto& Tree>
  requires tree_node<decltype(Tree)>
inline constexpr std::size_t storage_size = sizeof(mounted<Tree>);

// Builds the widgets of the constexpr tree `Tree` under `parent`. The result is built in
// the caller's variable, and carries its failure: `if (!root) ... root.error()`.
template <const auto& Tree>
  requires tree_node<decltype(Tree)>
mounted<Tree> mount(obj parent)
  pre(parent.raw() != nullptr)
{
  return mounted<Tree>{parent};
}

// The same, built in `memory` that is not a variable of its own, such as a slice of one
// region reserved at start. The caller ends it with std::destroy_at, which deletes the widgets.
template <const auto& Tree>
  requires tree_node<decltype(Tree)>
mounted<Tree>& mount_in(std::span<std::byte> memory, obj parent)
  pre(parent.raw() != nullptr)
  pre(memory.size() >= sizeof(mounted<Tree>))
  pre(reinterpret_cast<std::uintptr_t>(memory.data()) % alignof(mounted<Tree>) == 0)
{
  return *::new (static_cast<void*>(memory.data())) mounted<Tree>(parent);
}

// Builds the widgets of `Tree` under `parent` and leaves them to it, as widgets
// made with LVGL's C API are: they live until the parent is deleted.
// Returns the root, or an empty view if LVGL had no memory.
template <const auto& Tree>
  requires tree_node<decltype(Tree)>
obj place(obj parent)
  pre(parent.raw() != nullptr)
{
  static_assert(!detail::any_storage<std::remove_cvref_t<decltype(Tree)>>,
                "crui: crui::place leaves the widgets to their parent, and this tree keeps run-time "
                "storage that must live as long as they do. Keep it in a crui::mounted: "
                "crui::mount<ui>(parent), or crui::mount_in<ui>(memory, parent) for memory of your own.");
  mounted<Tree> built{parent};
  return built ? built.detach() : obj{};
}

}  // namespace crui
