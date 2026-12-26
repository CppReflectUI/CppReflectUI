#pragma once

// Lists: rows that the program adds, removes, moves and changes, each shown by a row
// template, a constant tree like any other.
//
//   struct track_id { int value; };
//   struct track {
//     track_id id;
//     const char* title;
//     crui::counter plays;
//   };
//
//   constinit crui::list<track, 20> tracks;            // room for 20 rows, chosen at compile time
//
//   constexpr auto ui = crui::column[
//       crui::each(tracks, &track::id)[                // a row for each track, known by its id
//           crui::row[crui::label({.text = crui::bind(&track::title)}),
//                   crui::label({.text = crui::bind(&track::plays, "{} plays")})]]];
//
//   auto root = crui::mount<ui>(display.screen());
//   if (!tracks.push_back({{1}, "Intro"})) { ... }   // builds one row; full or out of memory
//   tracks.insert(0, {{2}, "Outro"});                // builds one more, in front
//   tracks.update(1, [](track& t) { ++t.plays; });   // sets that row's bound properties again
//   tracks.move(0, 1);                               // moves the widgets of one row
//   tracks.erase(0);                                 // deletes the widgets of one row
//
// A change touches the widgets of its own row only. The widgets of the other rows stay, with
// their running animations, their tasks and the focus.
//
// The rows
//
//   A crui::list holds its rows in place: a row keeps its address from insert to erase, so a
//   label shows a text field of it without a copy. move() and insert() shift small numbers,
//   never the rows. Read a row with tracks[i]; change it with update(), which tells the views.
//   A change that does not fit is a result, not an error: insert() and push_back() return
//   list_error::full when the list is full, and change nothing.
//
// The views
//
//   crui::each(tracks, &track::id)[row] builds one row template for each row, in the widget that
//   holds the crui::each: crui::column for a list from top to bottom, crui::row for one from left to
//   right. A widget holds at most one crui::each; it may hold other children before and after it.
//   The key names a row. assign() replaces all rows, and a row whose key stays keeps its
//   widgets. A row whose key changes in update() is built anew. Keys are unique.
//
//   crui::bind(&track::title) in the row template follows a field of the row. It takes what a
//   binding to a state takes: a text (const char*, std::string or a char array), a
//   quantity, a named value, an enum, a bool, a color or a pointer. crui::bind(&track::plays,
//   "{} plays") formats a number. A state bound in a row template works as anywhere else.
//
//   .selected = crui::bind(current) makes a state of the key's type follow the selected row: a
//   click or the focus selects a row, and the selected row is `checked`, so the row template
//   styles it with .style_checked. .on_row = &start is called with each row that is built.
//
// What happens to a row when it goes
//
//   Its widgets are deleted. LVGL removes their event handlers, observers and animations with
//   them, and a task started with crui::spawn(work, row) ends. Its ids need no memory: a row is
//   reached through crui::row_view<template>{row}.get<"id">().
//
// Like all of LVGL, a list must only be changed from the UI thread, and not while one of its
// views follows a change (from an .on_row function).

#include <crui/detail/missing.hpp>
#include <crui/detail/page_memory.hpp>
#include <crui/computed.hpp>
#include <crui/state.hpp>
#include <crui/tree.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <new>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/list.hpp"> = true;
}  // namespace crui::detail

namespace crui {

// Why a change to a crui::list did not happen, or is not shown.
enum class list_error {
  full,           // the list holds as many rows as it can; nothing changed
  out_of_memory,  // LVGL had no memory for a row's widgets; see the function
};


namespace detail {

// ---- the model and its views -----------------------------------------------

enum class change_kind : std::uint8_t {
  inserted,  // a row was added at `at`
  erased,    // the row at `at` is about to go
  moved,     // the row at `at` moved to `to`
  changed,   // the row at `at` has new values
  reset,     // all rows may be new: assign() and clear()
  gone,      // the list itself goes
};

struct list_change {
  change_kind kind;
  std::size_t at;
  std::size_t to;
};

// Something that shows a list: crui::each's block, kept on the widget that holds the rows.
struct list_watcher {
  list_watcher* next;
  // Follows one change. False only when it could not show an inserted row, and then it
  // shows the list as it was before.
  bool (*follow)(list_watcher* self, const list_change& change);
};

// The watchers of one list, linked through the watchers themselves: no memory of its own.
class watcher_chain {
  // A walk over the watchers that runs: the one it tells next, kept where unlink() finds it, so a
  // watcher that ends another one (a handler of its row deletes a widget that holds both) is safe.
  struct walk {
    list_watcher* next;
    walk* outer;
  };

  list_watcher* first_ = nullptr;
  walk* walks_ = nullptr;
  bool telling_ = false;
  std::size_t going_ = no_row;

  // The next watcher of a walk, or null at its end or at `stop`.
  static list_watcher* step(walk& k, const list_watcher* stop = nullptr) {
    list_watcher* w = k.next;
    if (w == stop || w == nullptr) return nullptr;
    k.next = w->next;
    return w;
  }

 public:
  static constexpr std::size_t no_row = static_cast<std::size_t>(-1);

  // The row that goes, while the watchers hear of it: it is still in the list then. A view that
  // reads the list meanwhile leaves it out, whether it has heard of the erase yet or not: one
  // that was told first and moves again, and one that is made by another watcher.
  std::size_t going() const { return going_; }

  void link(list_watcher* w) {
    w->next = first_;
    first_ = w;
  }

  void unlink(const list_watcher* w) {
    for (walk* k = walks_; k != nullptr; k = k->outer)
      if (k->next == w) k->next = w->next;
    for (list_watcher** p = &first_; *p != nullptr; p = &(*p)->next) {
      if (*p == w) {
        *p = w->next;
        return;
      }
    }
  }

  bool telling() const { return telling_; }

  // A view reads the rows outside of a change (a window that moves): the list must not change
  // until it has done. hold() gives what release() takes back.
  bool hold() { return std::exchange(telling_, true); }
  void release(bool held_before) { telling_ = held_before; }

  // Tells the watchers, in order, until one cannot follow. Returns that one, or null.
  list_watcher* tell(const list_change& c) {
    telling_ = true;
    going_ = c.kind == change_kind::erased ? c.at : no_row;
    list_watcher* failed = nullptr;
    walk k{first_, walks_};
    walks_ = &k;
    for (list_watcher* w = step(k); w != nullptr && failed == nullptr; w = step(k))
      if (!w->follow(w, c)) failed = w;
    walks_ = k.outer;
    going_ = no_row;
    telling_ = false;
    return failed;
  }

  // Tells every watcher, whatever each answers: a reset cannot be undone, so each view must
  // follow it or show nothing. True if every one could follow.
  bool tell_all(const list_change& c) {
    telling_ = true;
    bool all = true;
    walk k{first_, walks_};
    walks_ = &k;
    for (list_watcher* w = step(k); w != nullptr; w = step(k)) all = w->follow(w, c) && all;
    walks_ = k.outer;
    telling_ = false;
    return all;
  }

  // Tells the watchers before `stop`: they undo what `stop` could not follow.
  void tell_until(const list_change& c, const list_watcher* stop) {
    telling_ = true;
    going_ = c.kind == change_kind::erased ? c.at : no_row;
    walk k{first_, walks_};
    walks_ = &k;
    for (list_watcher* w = step(k, stop); w != nullptr; w = step(k, stop)) w->follow(w, c);
    walks_ = k.outer;
    going_ = no_row;
    telling_ = false;
  }

  // The list goes: every watcher forgets it.
  void end() {
    for (list_watcher* w = first_; w != nullptr;) {
      list_watcher* next = w->next;
      w->follow(w, {change_kind::gone, 0, 0});
      w = next;
    }
    first_ = nullptr;
  }
};

// Reaches the watchers of a list for crui::each, which holds a pointer to a const list.
struct list_access {
  template <class L>
  static watcher_chain& watchers(const L& l) {
    return l.watchers_;
  }
};

// What crui::each shows: something with rows of one type, a capacity, and watchers.
template <class S>
concept row_source = requires(const S& s, std::size_t i) {
  typename S::value_type;
  { s.size() } -> std::same_as<std::size_t>;
  { s[i] } -> std::same_as<const typename S::value_type&>;
  { S::capacity() } -> std::same_as<std::size_t>;
  { list_access::watchers(s) } -> std::same_as<watcher_chain&>;
};

// Moves entry `from` of `a` to place `to`; the entries between shift by one.
template <class E>
constexpr void shift(E* a, std::size_t from, std::size_t to) {
  const E moved = a[from];
  for (; from < to; ++from) a[from] = a[from + 1];
  for (; from > to; --from) a[from] = a[from - 1];
  a[to] = moved;
}

// The smallest unsigned type that numbers N cells.
template <std::size_t N>
using cell_index = std::conditional_t<(N <= 0xff), std::uint8_t, std::uint16_t>;

}  // namespace detail

// A list of up to N rows of type T: the model of crui::each. See the top of this file.
// It is not copied or moved: views hold its address. Make it a constant-initialized global
// (`constinit`), as a state is.
template <class T, std::size_t N>
  requires detail::included<"crui/list.hpp">
class list<T, N> {
  static_assert(N > 0, "crui: a list holds at least one row: crui::list<track, 8>.");
  static_assert(N <= 0xffff, "crui: a list holds at most 65535 rows.");

  using index = detail::cell_index<N>;
  // Named through T: a state names crui::cfg, which a project may set after this header.
  using count_state = state<counter, typename detail::settings<T>::tag>;

  // A cell holds a row, or nothing. `none` is what a constant-initialized list holds.
  union cell {
    char none;
    T value;
    constexpr cell() : none() {}
    constexpr ~cell() {}
  };

  cell cells_[N];
  index order_[N]{};  // order_[0..size) are the cells of the rows, in order; the rest are free
  std::size_t size_ = 0;
  count_state count_{counter{0}};
  mutable detail::watcher_chain watchers_;
  friend detail::list_access;

 public:
  using value_type = T;

  constexpr list() {
    for (std::size_t i = 0; i < N; ++i) order_[i] = static_cast<index>(i);
  }
  list(const list&) = delete;
  list& operator=(const list&) = delete;

  // Deletes the rows of every view while LVGL runs, then the rows themselves.
  ~list() {
    if (lv_is_initialized()) clear();
    watchers_.end();
    for (std::size_t i = 0; i < size_; ++i) std::destroy_at(&cells_[order_[i]].value);
  }

  static constexpr std::size_t capacity() { return N; }
  std::size_t size() const { return size_; }
  bool empty() const { return size_ == 0; }

  // The number of rows as a state, to bind to or compute from:
  //   crui::computed has_rows{[](crui::counter n) { return n.value > 0; }, tracks.count()};
  constexpr const count_state& count() const { return count_; }

  const T& operator[](std::size_t i) const
    pre(i < size())
  {
    return cells_[order_[i]].value;
  }

  class iterator {
    const list* l_ = nullptr;
    std::size_t i_ = 0;

   public:
    using value_type = T;
    using difference_type = std::ptrdiff_t;
    iterator() = default;
    iterator(const list* l, std::size_t i) : l_(l), i_(i) {}
    const T& operator*() const { return (*l_)[i_]; }
    iterator& operator++() {
      ++i_;
      return *this;
    }
    iterator operator++(int) {
      iterator was = *this;
      ++i_;
      return was;
    }
    friend bool operator==(const iterator&, const iterator&) = default;
  };

  iterator begin() const { return {this, 0}; }
  iterator end() const { return {this, size_}; }

  // Adds a row before row `at`; at == size() adds it at the end. Every view builds its widgets.
  // list_error::full: the list is full. list_error::out_of_memory: LVGL had no memory for the
  // widgets of the row. Either way the list is as it was.
  [[nodiscard]] std::expected<void, list_error> insert(std::size_t at, T value)
    pre(at <= size())
    pre(!telling())
  {
    if (size_ == N) return std::unexpected(list_error::full);
    const index c = order_[size_];
    std::construct_at(&cells_[c].value, std::move(value));
    detail::shift(order_, size_, at);
    ++size_;
    if (const auto* failed = watchers_.tell({detail::change_kind::inserted, at, 0})) {
      watchers_.tell_until({detail::change_kind::erased, at, 0}, failed);
      remove(at);
      return std::unexpected(list_error::out_of_memory);
    }
    count_ = counter{static_cast<std::int32_t>(size_)};
    return {};
  }

  [[nodiscard]] std::expected<void, list_error> push_back(T value)
    pre(!telling())
  {
    return insert(size_, std::move(value));
  }

  // Removes row `at`. Every view deletes its widgets.
  void erase(std::size_t at)
    pre(at < size())
    pre(!telling())
  {
    watchers_.tell({detail::change_kind::erased, at, 0});
    remove(at);
    count_ = counter{static_cast<std::int32_t>(size_)};
  }

  // Moves row `from` to place `to`; the rows between shift by one. Every view moves its widgets.
  void move(std::size_t from, std::size_t to)
    pre(from < size() && to < size())
    pre(!telling())
  {
    if (from == to) return;
    detail::shift(order_, from, to);
    watchers_.tell({detail::change_kind::moved, from, to});
  }

  // Changes row `at` with `f(row)`, then every view sets the bound properties of that row again.
  // A row whose key `f` changes is a new row: its widgets are built anew.
  template <class F>
    requires std::invocable<F&, T&>
  void update(std::size_t at, F f)
    pre(at < size())
    pre(!telling())
  {
    f(cells_[order_[at]].value);
    watchers_.tell({detail::change_kind::changed, at, 0});
  }

  // Replaces all rows with copies of `rows`. A view keeps the widgets of each row whose key it
  // still finds, and moves them into place. list_error::full: `rows` has more than N rows, and
  // nothing changed. list_error::out_of_memory: a view could not build a row; it shows no
  // rows until the next change.
  template <class R>
    requires requires(const R& r) {
      { r.size() } -> std::convertible_to<std::size_t>;
      { *r.begin() } -> std::convertible_to<const T&>;
      r.end();
    }
  [[nodiscard]] std::expected<void, list_error> assign(const R& rows)
    pre(!telling())
  {
    return assign_from(rows, rows.size());
  }

  template <std::size_t M>
  [[nodiscard]] std::expected<void, list_error> assign(const T (&rows)[M])
    pre(!telling())
  {
    return assign_from(rows, M);
  }

  // Removes all rows. Every view deletes its widgets first.
  void clear()
    pre(!telling())
  {
    const std::size_t had = size_;
    size_ = 0;
    watchers_.tell_all({detail::change_kind::reset, 0, 0});
    size_ = had;
    destroy_rows();
    count_ = counter{0};
  }

  // True while the views follow a change: the list must not change then.
  bool telling() const { return watchers_.telling(); }

 private:
  template <class R>
  std::expected<void, list_error> assign_from(const R& rows, std::size_t count) {
    if (count > N) return std::unexpected(list_error::full);
    destroy_rows();
    for (const T& r : rows) std::construct_at(&cells_[order_[size_++]].value, r);
    const bool shown = watchers_.tell_all({detail::change_kind::reset, 0, 0});
    count_ = counter{static_cast<std::int32_t>(size_)};
    if (!shown) return std::unexpected(list_error::out_of_memory);
    return {};
  }

  // Takes row `at` out and destroys it; its cell becomes free.
  void remove(std::size_t at) {
    std::destroy_at(&cells_[order_[at]].value);
    detail::shift(order_, at, size_ - 1);
    --size_;
  }

  void destroy_rows() {
    for (std::size_t i = 0; i < size_; ++i) std::destroy_at(&cells_[order_[i]].value);
    size_ = 0;
  }
};

// ---- keys -------------------------------------------------------------------

namespace detail {

// What names one row. Like the value of a state: a named value or an enum. A plain integer
// only where rules.raw_integer_state of the settings allows one.
template <class K>
concept row_key =
    strong_value<K> || std::is_enum_v<K> || (integer<K> && project<typename settings<K>::tag>.rules.raw_integer_state);

// A key as the whole number a state's subject holds for it.
template <class K>
constexpr std::int32_t key_number(const K& k) {
  if constexpr (strong_value<K>)
    return static_cast<std::int32_t>(k.[:strong_member<K>():]);
  else
    return static_cast<std::int32_t>(k);
}

// ---- bindings to the fields of a row -----------------------------------------

// The value of a field, in the form the property takes it from.
struct row_value {
  std::int32_t number;  // a quantity, a length as LVGL's coordinate, a named value, an enum, a bool or an integer
  const void* pointer;  // a text or a pointer
  lv_color_t color;
};

inline row_value field_value(const char* text) { return {.number = 0, .pointer = text, .color = {}}; }
inline row_value field_value(const std::string& text) { return field_value(text.c_str()); }
template <std::size_t M>
row_value field_value(const char (&text)[M]) {
  return field_value(&text[0]);
}
inline row_value field_value(length l) { return {.number = l.raw(), .pointer = nullptr, .color = {}}; }
inline row_value field_value(lv_color_t c) { return {.number = 0, .pointer = nullptr, .color = c}; }
template <class P>
  requires std::is_pointer_v<P>
row_value field_value(P p) {
  return {.number = 0, .pointer = p, .color = {}};
}
template <integer_quantity Q>
row_value field_value(const Q& q) {
  return {.number = static_cast<std::int32_t>(q.numerical_value_in(Q::unit)), .pointer = nullptr, .color = {}};
}
template <strong_value S>
row_value field_value(const S& s) {
  return {.number = key_number(s), .pointer = nullptr, .color = {}};
}
template <plain_state_value V>
row_value field_value(V v) {
  return {.number = static_cast<std::int32_t>(v), .pointer = nullptr, .color = {}};
}

inline lv_color_t from_row(const row_value& v, as<lv_color_t>) { return v.color; }
template <class P>
  requires std::is_pointer_v<P>
P from_row(const row_value& v, as<P>) {
  return static_cast<P>(const_cast<void*>(v.pointer));
}
template <class V>
V from_row(const row_value& v, as<V>) {
  return from_number(v.number, as<V>{});
}

// A field that a text property shows as it is.
template <class F>
concept text_field = std::same_as<F, const char*> || std::same_as<F, std::string> ||
                     (std::is_array_v<F> && std::same_as<std::remove_extent_t<F>, char>);

// What a binding to a field of type F hands the property: a text, or F itself.
template <class F>
struct field_type {
  using type = F;
};
template <text_field F>
struct field_type<F> {
  using type = const char*;
};

// One bound field: a constant that the binding points to, made by crui::bind(&T::field).
struct row_field {
  row_value (*read)(const row_field* self, const void* row);
};

template <class C, class F>
struct row_field_of : row_field {
  F C::* member;

  static row_value read_member(const row_field* self, const void* row) {
    const auto* me = static_cast<const row_field_of*>(self);
    return field_value(static_cast<const C*>(row)->*(me->member));
  }
};

template <class F>
consteval void check_field() {
  static_assert(!std::same_as<F, std::string_view>,
                "crui: a std::string_view field has no ending zero, which LVGL needs. Make the field "
                "a const char*, a std::string or a char array.");
  static_assert(text_field<F> || std::same_as<F, std::string_view> || state_value<F>,
                "crui: a field of a row follows like a state: a text (const char*, std::string or a "
                "char array), a quantity, a length, a named value, an enum, a bool, an "
                "lv_color_t or a pointer.");
  static_assert(!integer<F> || project<typename settings<F>::tag>.rules.raw_integer_state,
                "crui: a field of a plain integer does not say what the number is. If it is a "
                "measure, give it a unit with mp-units. If it counts things, use crui::counter. For "
                "anything else, name it: `struct pages { int value; };`. To allow plain integers, "
                "set rules.raw_integer_state in the settings.");
}

// The room a formatted number needs: the format, and an int32 with its sign.
consteval std::size_t format_room(const char* format) {
  return std::char_traits<char>::length(format) + 12;
}

// Writes the decimal digits of n at `out`. Returns the end.
inline char* write_decimal(char* out, std::int32_t n) {
  std::int64_t v = n;
  if (v < 0) {
    *out++ = '-';
    v = -v;
  }
  char digits[12];
  std::size_t count = 0;
  do digits[count++] = static_cast<char>('0' + v % 10);
  while ((v /= 10) > 0);
  while (count > 0) *out++ = digits[--count];
  return out;
}

// Writes `format` with its %d replaced by n, and each %% as %. A text binding's format has
// exactly one %d (see crui::text_format).
inline void format_number(char* out, const char* format, std::int32_t n) {
  for (const char* f = format; *f != '\0'; ++f) {
    if (f[0] == '%' && f[1] == 'd') {
      out = write_decimal(out, n);
      ++f;
    } else {
      *out++ = *f;
      if (f[0] == '%' && f[1] == '%') ++f;
    }
  }
  *out = '\0';
}

}  // namespace detail

// Binds a property of a row template to a field of the row: .text = crui::bind(&track::title).
// Only in the row template of crui::each.
template <class C, class F>
  requires(!std::is_function_v<F>)
consteval detail::row_binding<typename detail::field_type<F>::type> bind(F C::* field) {
  detail::check_field<F>();
  const detail::row_field* f =
      std::define_static_object(detail::row_field_of<C, F>{{&detail::row_field_of<C, F>::read_member}, field});
  return {f, &detail::row_field_marker};
}

// Binds a text property of a row template to a number field through a format:
// .text = crui::bind(&track::plays, "{} plays").
template <class C, class F>
  requires(!std::is_function_v<F>)
consteval detail::row_formatted_binding<F> bind(F C::* field, text_format format) {
  detail::check_field<F>();
  const detail::row_field* f =
      std::define_static_object(detail::row_field_of<C, F>{{&detail::row_field_of<C, F>::read_member}, field});
  return {f, &detail::row_field_marker, format.printf};
}

template <class C, class F>
void bind(F C::*) = delete(
    "crui: crui::bind(&T::member) follows a data member of a row. A member function has no value "
    "to show: keep the value in a field of the row.");

namespace detail {

// ---- applying the fields of a row ----------------------------------------------

// The child of `w` built from kid number K of its node: LVGL adds a widget's own children
// (the label of a text area) before the tree's.
template <std::size_t K, std::size_t Kids>
lv_obj_t* tree_child_of(lv_obj_t* w) {
  const auto own = static_cast<std::int32_t>(lv_obj_get_child_count(w)) - static_cast<std::int32_t>(Kids);
  return lv_obj_get_child(w, own + static_cast<std::int32_t>(K));
}

// Sets one property of `w`, member I of the node at Path, from the field of `row` it follows.
template <const auto& Tree, std::size_t I, std::size_t... Path>
void apply_field(lv_obj_t* w, const void* row) {
  constexpr const auto& N = descend<Path...>(Tree);
  constexpr auto W = std::remove_cvref_t<decltype(N)>::kind;
  constexpr auto a = N.p.[:members_of_kept<W>[I]:];
  using A = std::remove_cvref_t<decltype(a)>;
  static_assert(std::tuple_size_v<typename A::types> == 1,
                "crui: this property takes more than one value and cannot follow a field of a row.");
  using V = std::tuple_element_t<0, typename A::types>;
  constexpr auto setter = targets<W>[I];

  const auto* field = static_cast<const row_field*>(a.bound);
  const row_value got = field->read(field, row);
  if constexpr (std::same_as<V, const char*> && !is_null(a.bound_format)) {
    char text[format_room(a.bound_format)];
    format_number(text, a.bound_format, got.number);
    set_property<W, setter, false>(w, static_cast<const char*>(text));
  } else if constexpr (std::same_as<V, const char*>) {
    // The text lives in the row, which outlives its widgets and tells them when it changes.
    // LVGL reads a null text as "show the old one again": a null field shows nothing.
    const auto* text = static_cast<const char*>(got.pointer);
    set_property<W, setter, true>(w, text != nullptr ? text : "");
  } else {
    [:setter:](w, lower(from_row(got, as<V>{})));
  }
}

// Whether member I of a kept property set follows a field of a row.
template <const auto& Tree, std::size_t I, std::size_t... Path>
consteval bool follows_field() {
  constexpr const auto& N = descend<Path...>(Tree);
  constexpr auto W = std::remove_cvref_t<decltype(N)>::kind;
  constexpr auto m = members_of_kept<W>[I];
  if constexpr (is_maybe<std::remove_cvref_t<decltype(N.p.[:m:])>>)
    return false;
  else
    return N.p.[:m:].follows == follows_row_field;
}

// Whether the node at Path, or one below it, follows a field of a row.
template <const auto& Tree, std::size_t... Path>
consteval bool has_fields() {
  using node_type = std::remove_cvref_t<decltype(descend<Path...>(Tree))>;
  if constexpr (is_structural<node_type>) {
    return false;
  } else {
    bool any = false;
    template for (constexpr auto i : set_members<Tree, Path...>) any = any || follows_field<Tree, i, Path...>();
    template for (constexpr auto k : indices<kid_count<node_type>>) any = any || has_fields<Tree, Path..., k>();
    return any;
  }
}

// Sets every property of the row whose root is `w` that follows a field of `row`. The node at
// Path is the root of the row template. The same step builds a row and changes one. Setting a
// property may run a handler of the row, and that may delete the widget that holds the rows:
// `ended` is then true, and nothing of the row is touched any more.
template <const auto& Tree, std::size_t... Path>
void apply_row(lv_obj_t* w, const void* row, const bool& ended) {
  using node_type = std::remove_cvref_t<decltype(descend<Path...>(Tree))>;
  template for (constexpr auto i : set_members<Tree, Path...>) {
    if constexpr (follows_field<Tree, i, Path...>()) {
      if (ended) return;
      apply_field<Tree, i, Path...>(w, row);
    }
  }
  template for (constexpr auto k : indices<kid_count<node_type>>) {
    if constexpr (has_fields<Tree, Path..., k>()) {
      if (ended) return;
      apply_row<Tree, Path..., k>(tree_child_of<k, kid_count<node_type>>(w), row, ended);
    }
  }
}

// ---- the ids of a row ------------------------------------------------------------

// The ids of a row template, checked to be unique.
template <class Node>
consteval std::vector<id_entry> ids_in(const Node& n) {
  std::vector<id_entry> out;
  collect(out, n);
  for (std::size_t i = 0; i < out.size(); ++i)
    for (std::size_t j = i + 1; j < out.size(); ++j)
      if (out[i].name == out[j].name)
        fail("crui: the id '" + str(out[i].name) + "' is used twice in one row template. Ids must be unique.");
  return out;
}

// The kid numbers that lead from `n` to the node with the id `name`. Empty if it is `n`.
template <fixed W, class... Kids>
consteval bool find_id(const node<W, Kids...>& n, std::string_view name, std::vector<std::size_t>& path) {
  if (n.id() == name) return true;
  bool found = false;
  template for (constexpr auto k : indices<sizeof...(Kids)>) {
    if (!found) {
      path.push_back(k);
      found = find_id(kid<k>(n.kids), name, path);
      if (!found) path.pop_back();
    }
  }
  return found;
}
template <class S>
  requires is_structural<S>
consteval bool find_id(const S&, std::string_view, std::vector<std::size_t>&) {
  return false;
}

template <const auto& Template>
consteval std::meta::info row_id_view(std::string_view name) {
  const auto ids = ids_in(Template);
  std::string valid;
  for (const auto& id : ids) {
    if (id.name == name) return id.view;
    valid += (valid.empty() ? "" : ", ") + str(id.name);
  }
  fail("crui: the row template has no id '" + str(name) + "'. Its ids: " +
       (valid.empty() ? str("none") : valid) + ".");
}

template <const auto& Template, fixed Name>
inline constexpr auto row_id_path = [] {
  std::vector<std::size_t> path;
  find_id(Template, Name.sv(), path);
  return std::define_static_array(path);
}();

// The widget with the id Name in a row built from `Template`, whose root is `w`: the kid
// numbers of its path, followed one level at a time. Taken... are the levels done so far.
template <const auto& Template, fixed Name, std::size_t... Taken>
lv_obj_t* child_on_path(lv_obj_t* w) {
  constexpr auto path = row_id_path<Template, Name>;
  if constexpr (sizeof...(Taken) == path.size()) {
    return w;
  } else {
    using node_type = std::remove_cvref_t<decltype(descend<Taken...>(Template))>;
    constexpr std::size_t k = path[sizeof...(Taken)];
    return child_on_path<Template, Name, Taken..., k>(tree_child_of<k, kid_count<node_type>>(w));
  }
}

}  // namespace detail

// The widgets of one row, by the ids of its row template: crui::row_view<card>{row}.get<"title">().
// `card` is the constexpr row template given to crui::each. A row needs no memory for its ids:
// get<>() follows the template from the row's root.
template <const auto& Template>
  requires tree_node<decltype(Template)>
class row_view {
  lv_obj_t* root_;

 public:
  constexpr explicit row_view(obj root) : root_(root.raw()) {}

  obj root() const { return obj{root_}; }

  // A typed view of the widget with this id in the row.
  template <detail::fixed Name>
  auto get() const {
    // A check in the body, not pre(): GCC 16.2 crashes on pre() with a deduced return type.
    contract_assert(root_ != nullptr);
    using view_type = typename[:detail::row_id_view<Template>(Name.sv()):];
    return view_type{detail::child_on_path<Template, Name>(root_)};
  }
};

namespace detail {

// ---- crui::each ------------------------------------------------------------------

// The selected row's key, as a binding to a state of the key's type: crui::bind(current).
template <class K>
struct selection {
  binding<K> state{};

  constexpr selection() = default;
  template <class U>
  constexpr selection(binding<U> b) : state{b.source, b.ops} {
    static_assert(std::same_as<U, K>,
                  "crui: .selected follows the key of the selected row. Bind a state of the key's "
                  "type: `constinit crui::state<track_id> current{};`, then .selected = crui::bind(current).");
  }
};

// What crui::each takes after the key, all optional: {.on_row = &start, .selected = crui::bind(current)}.
template <class T, class K>
struct each_options {
  void (*on_row)(obj row, const T& value) = nullptr;  // called with each row that is built
  selection<K> selected{};                            // the state that follows the selected row
};

template <class S, class T, class K, class... Row>
struct each_node;

}  // namespace detail

template <class S, class T, class K, class... Row>
inline constexpr bool detail::is_structural<detail::each_node<S, T, K, Row...>> = true;

namespace detail {

// Gives an object the flag of the pass that runs on it, which its deletion sets. Not inlined, on purpose: when the
// object was deleted the pass cannot take the pointer back, and GCC, which cannot know that the object is gone,
// then reports the address of a local variable that outlives its function (-Wdangling-pointer at -O2, an error
// in a build with -Werror such as ESP-IDF's).
[[gnu::noinline]] inline void tell_of_the_end(bool*& slot, bool& flag) { slot = &flag; }

class each_view;
template <const auto& Tree, std::size_t... Path>
struct each_parts;

// Whether the root of a row template sets .checked: the state that .selected gives.
template <class Node>
consteval bool sets_checked(const Node& n) {
  if constexpr (requires { n.p.checked; })
    return n.p.checked.set;
  else
    return false;
}

// What a view needs of the list it shows and of its row template: one table for each crui::each
// of a program, made at compile time. The logic is in each_view, which is no template, so
// a program has its code once, however many lists it shows.
struct each_kind {
  std::size_t capacity;
  std::size_t (*size)(const void* rows);
  const void* (*at)(const void* rows, std::size_t i);  // row i of the list
  std::int32_t (*key)(const void* row);
  watcher_chain& (*watchers)(const void* rows);
  // The widgets of `row`, after the other children of `outlet`, with its fields set; null if
  // LVGL had no memory, and then nothing of them is left, or if `ended` became true.
  lv_obj_t* (*build)(lv_obj_t* outlet, const void* row, const bool& ended);
  // Sets the fields of a row again, until `ended` is true: a handler deleted the outlet.
  void (*apply)(lv_obj_t* widgets, const void* row, const bool& ended);
  void (*on_row)(lv_obj_t* widgets, const void* row);  // .on_row, or null
  lv_subject_t* (*selection)();                        // the state of .selected, or null
};

// The block that crui::each keeps for one view: it follows the list and keeps the key of each
// row it shows, so that a reset finds the widgets of a key again. It lives on LVGL's heap,
// as long as the widget that holds the rows: start() makes it, that widget's deletion frees
// it. Row i is that widget's child first_ + i. The keys follow the block in the same allocation.
//
// Building a row, setting its fields, .on_row and deleting a row may each run a handler of the
// program, and that may delete the widget that holds the rows, and with it this block. Each pass
// keeps a flag on its stack that the deletion sets (ended_), hands it down as `ended`, and reads
// nothing of the block or of its widgets once it is true. A function that returns bool returns
// false then.
class each_view : list_watcher {
  const each_kind* kind_;
  const void* rows_;  // null once the list is gone
  lv_obj_t* outlet_;
  std::size_t first_;
  std::size_t shown_ = 0;
  bool broken_ = false;           // LVGL had no memory to follow a reset: no rows are shown
  lv_obj_t* selected_ = nullptr;  // the row in the checked state
  bool quiet_ = false;            // the view deletes a row: the focus that LVGL moves selects nothing
  bool* ended_ = nullptr;         // where the pass that runs reads that the block was freed under it
  std::int32_t* keys_;            // capacity + 1: a row with a new key is built before the old goes

  each_view(const each_kind& kind, const void* rows, lv_obj_t* outlet, std::int32_t* keys)
      : list_watcher{nullptr, &each_view::follow},
        kind_(&kind),
        rows_(rows),
        outlet_(outlet),
        first_(static_cast<std::size_t>(lv_obj_get_child_count(outlet))),
        keys_(keys) {}

 public:
  // Builds the rows in `outlet`, the widget that holds the crui::each, and follows the list from
  // now on. False if LVGL had no memory; deleting `outlet` then cleans up.
  static bool start(lv_obj_t* outlet, const each_kind& kind, const void* rows) {
    const std::size_t keys_size = (kind.capacity + 1) * sizeof(std::int32_t);
    void* memory = lv_malloc(sizeof(each_view) + keys_size);
    if (memory == nullptr) return false;
    auto* keys = reinterpret_cast<std::int32_t*>(static_cast<unsigned char*>(memory) + sizeof(each_view));
    auto* self = ::new (memory) each_view(kind, rows, outlet, keys);
    if (lv_obj_add_event_cb(outlet, &each_view::on_outlet_delete, LV_EVENT_DELETE, self) == nullptr) {
      self->~each_view();
      lv_free(memory);
      return false;
    }
    kind.watchers(rows).link(self);
    bool ended = false;
    tell_of_the_end(self->ended_, ended);
    const bool filled = self->follow_selection() && self->fill(ended);
    if (ended) return false;
    self->ended_ = nullptr;
    return filled;
  }

 private:
  std::size_t size() const { return kind_->size(rows_); }
  const void* value_at(std::size_t i) const { return kind_->at(rows_, i); }
  lv_obj_t* row(std::size_t i) const { return lv_obj_get_child(outlet_, static_cast<std::int32_t>(first_ + i)); }

  static void on_outlet_delete(lv_event_t* e) {
    auto* self = static_cast<each_view*>(lv_event_get_user_data(e));
    if (self->ended_ != nullptr) *self->ended_ = true;
    self->close();
    self->~each_view();
    lv_free(self);
  }

  // Lets go of the list, and of the rows, which LVGL deletes after this.
  void close() {
    if (rows_ != nullptr) kind_->watchers(rows_).unlink(this);
    if (kind_->selection == nullptr) return;
    for (std::size_t i = 0; i < shown_; ++i) lv_obj_remove_event_cb_with_user_data(row(i), &each_view::on_row_event, this);
  }

  static bool follow(list_watcher* w, const list_change& c) {
    auto* self = static_cast<each_view*>(w);
    if (c.kind == change_kind::gone) {
      self->rows_ = nullptr;
      return true;
    }
    bool ended = false;
    tell_of_the_end(self->ended_, ended);
    const bool followed = self->broken_ ? self->mend(c, ended) : self->follow_change(c, ended);
    if (ended) return true;  // the view is gone: nothing of it is left to undo
    self->ended_ = nullptr;
    return followed;
  }

  // A view that shows nothing tries again with each change. An erased row is still in the list
  // while the views hear of it: fill after the change.
  bool mend(const list_change& c, const bool& ended) {
    if (c.kind == change_kind::erased) return true;
    const bool filled = fill(ended);
    if (!ended) broken_ = !filled;
    return true;
  }

  bool follow_change(const list_change& c, const bool& ended) {
    switch (c.kind) {
      case change_kind::inserted:
        return build_row(c.at, ended) || ended;
      case change_kind::erased:
        erase_row(c.at, ended);
        return true;
      case change_kind::moved:
        move_row(c.at, c.to);
        return true;
      case change_kind::changed:
        change_row(c.at, ended);
        return true;
      default:
        return reset(ended);
    }
  }

  // Builds the rows of the whole list. On failure no rows are shown.
  bool fill(const bool& ended) {
    for (std::size_t i = 0; i < size(); ++i) {
      if (build_row(i, ended)) continue;
      clear_rows(ended);
      return false;
    }
    return true;
  }

  void clear_rows(const bool& ended) {
    while (!ended && shown_ > 0) erase_row(shown_ - 1, ended);
  }

  // Builds the widgets of list row `at`, at its place. False if LVGL had no memory; then
  // nothing is left of them.
  bool build_row(std::size_t at, const bool& ended) {
    // What the view hangs on a row and what .on_row starts for it is counted by the data, as the row is.
    const outside_pages_while counted_by_the_data;
    const void* value = value_at(at);
    lv_obj_t* w = kind_->build(outlet_, value, ended);
    if (w == nullptr) return false;
    if (!hook(w)) {
      lv_obj_delete(w);
      return false;
    }
    lv_obj_move_to_index(w, static_cast<std::int32_t>(first_ + at));
    shift(keys_, shown_, at);
    keys_[at] = kind_->key(value);
    ++shown_;
    mark(w, at);
    if (kind_->on_row != nullptr) kind_->on_row(w, value);
    return !ended;
  }

  void erase_row(std::size_t at, const bool& ended) {
    lv_obj_t* w = row(at);
    if (w == selected_) selected_ = nullptr;
    quiet_ = true;
    lv_obj_delete(w);
    if (ended) return;
    quiet_ = false;
    shift(keys_, at, shown_ - 1);
    --shown_;
  }

  void move_row(std::size_t from, std::size_t to) {
    lv_obj_move_to_index(row(from), static_cast<std::int32_t>(first_ + to));
    shift(keys_, from, to);
  }

  // The same key: the bound properties are set again. A new key: a new row, unless LVGL has no
  // memory for it; then the old widgets show the new values.
  void change_row(std::size_t at, const bool& ended) {
    const void* value = value_at(at);
    const std::int32_t k = kind_->key(value);
    if (k != keys_[at] && build_row(at, ended)) return erase_row(at + 1, ended);
    if (ended) return;
    keys_[at] = k;
    kind_->apply(row(at), value, ended);
  }

  // All rows may be new. The rows whose key went are deleted; each other key keeps its
  // widgets, which move into place; a new key gets a new row.
  bool reset(const bool& ended) {
    drop_missing(ended);
    for (std::size_t i = 0; !ended && i < size(); ++i)
      if (!place_row(i, ended)) return give_up(ended);
    while (!ended && shown_ > size()) erase_row(shown_ - 1, ended);  // the rows of a key given twice
    return true;
  }

  // A reset that LVGL had no memory for: no rows are shown.
  bool give_up(const bool& ended) {
    clear_rows(ended);
    if (ended) return true;
    broken_ = true;
    return false;
  }

  bool has_key(std::int32_t k) const {
    for (std::size_t i = 0; i < size(); ++i)
      if (kind_->key(value_at(i)) == k) return true;
    return false;
  }

  // Deletes the rows whose key the list no longer has, and the later rows of a key shown twice:
  // then no more rows are shown than the list has, and the keys fit their room.
  void drop_missing(const bool& ended) {
    for (std::size_t i = ended ? 0 : shown_; !ended && i-- > 0;)
      if (!has_key(keys_[i]) || shown_before(i)) erase_row(i, ended);
  }

  bool shown_before(std::size_t i) const {
    for (std::size_t j = 0; j < i; ++j)
      if (keys_[j] == keys_[i]) return true;
    return false;
  }

  bool place_row(std::size_t i, const bool& ended) {
    const std::int32_t k = kind_->key(value_at(i));
    std::size_t j = i;
    while (j < shown_ && keys_[j] != k) ++j;
    if (j == shown_) return build_row(i, ended) || ended;
    if (j != i) move_row(j, i);
    kind_->apply(row(i), value_at(i), ended);
    return true;
  }

  // ---- selection ----

  // Follows the state of .selected, if there is one.
  bool follow_selection() {
    if (kind_->selection == nullptr) return true;
    lv_subject_t* s = kind_->selection();
    return s != nullptr && lv_subject_add_observer_obj(s, &each_view::on_selected, outlet_, this) != nullptr;
  }

  // Lets a click or the focus select the row `w`.
  bool hook(lv_obj_t* w) {
    if (kind_->selection == nullptr) return true;
    return lv_obj_add_event_cb(w, &each_view::on_row_event, LV_EVENT_ALL, this) != nullptr;
  }

  // Gives row `w`, at `at`, the checked state if its key is the selected one.
  void mark(lv_obj_t* w, std::size_t at) {
    if (kind_->selection == nullptr) return;
    lv_subject_t* s = kind_->selection();
    if (s != nullptr && lv_subject_get_int(s) == keys_[at]) select_row(w);
  }

  void select_row(lv_obj_t* w) {
    if (w == selected_) return;
    if (selected_ != nullptr) lv_obj_remove_state(selected_, LV_STATE_CHECKED);
    if (w != nullptr) lv_obj_add_state(w, LV_STATE_CHECKED);
    selected_ = w;
  }

  // The selected key changed: the checked state moves to its row, or to none.
  static void on_selected(lv_observer_t* o, lv_subject_t* s) {
    auto* self = static_cast<each_view*>(lv_observer_get_user_data(o));
    const std::int32_t k = lv_subject_get_int(s);
    lv_obj_t* w = nullptr;
    for (std::size_t i = 0; i < self->shown_ && w == nullptr; ++i)
      if (self->keys_[i] == k) w = self->row(i);
    self->select_row(w);
  }

  // A click on a row, or the focus moving to it, selects it.
  static void on_row_event(lv_event_t* e) {
    const lv_event_code_t code = lv_event_get_code(e);
    if (code != LV_EVENT_CLICKED && code != LV_EVENT_FOCUSED) return;
    auto* self = static_cast<each_view*>(lv_event_get_user_data(e));
    if (self->quiet_) return;
    lv_obj_t* w = lv_event_get_current_target_obj(e);
    const auto at = static_cast<std::size_t>(lv_obj_get_index(w)) - self->first_;
    if (lv_subject_t* s = self->kind_->selection()) lv_subject_set_int(s, self->keys_[at]);
  }
};

// The table of one crui::each: the node at Path of `Tree`.
template <const auto& Tree, std::size_t... Path>
struct each_parts {
  static constexpr const auto& node = descend<Path...>(Tree);
  using source = std::remove_cvref_t<decltype(*node.rows)>;
  using row_type = typename source::value_type;
  static constexpr std::size_t row_ids = ids_in(descend<Path..., 0>(Tree)).size();

  static std::size_t size(const void* rows) { return static_cast<const source*>(rows)->size(); }
  static const void* at(const void* rows, std::size_t i) { return &(*static_cast<const source*>(rows))[i]; }
  static std::int32_t key(const void* row) { return key_number(static_cast<const row_type*>(row)->*node.key); }
  static watcher_chain& watchers(const void* rows) { return list_access::watchers(*static_cast<const source*>(rows)); }

  static lv_obj_t* build_row(lv_obj_t* outlet, const void* row, const bool& ended) {
    const outside_pages_while counted_by_the_data;
    std::array<lv_obj_t*, row_ids + 1> ids{};  // a row keeps no ids: see crui::row_view
    // The build reads the view's flag: it touches nothing once the list's widget is gone.
    build_state st{.next_id = ids.data(), .flag = &ended};
    lv_obj_t* w = build<Tree, Path..., 0>(outlet, st);
    if (ended || w == nullptr) return nullptr;
    if (!st.ok) {
      lv_obj_delete(w);
      return nullptr;
    }
    apply_row<Tree, Path..., 0>(w, row, ended);
    return ended ? nullptr : w;
  }

  static void apply(lv_obj_t* w, const void* row, const bool& ended) { apply_row<Tree, Path..., 0>(w, row, ended); }
  static void on_row(lv_obj_t* w, const void* row) { node.options.on_row(obj{w}, *static_cast<const row_type*>(row)); }

  static_assert(is_null(node.options.selected.state.source) || !sets_checked(descend<Path..., 0>(Tree)),
                "crui: .selected gives the selected row the checked state, and this row template sets "
                ".checked itself. Keep one of them.");

  static lv_subject_t* selection() {
    const auto& b = node.options.selected.state;
    return b.ops().subject(b.source);
  }

  static constexpr each_kind kind{source::capacity(), &size, &at, &key, &watchers, &build_row, &apply,
                                  is_null(node.options.on_row) ? nullptr : &on_row,
                                  is_null(node.options.selected.state.source) ? nullptr : &selection};
};

template <class S, class T, class K, class... Row>
struct each_node {
  const S* rows;
  K T::* key;
  each_options<T, K> options;
  detail::kids<Row...> kids{};

  // The row template in the [] form: crui::each(tracks, &track::id)[crui::label(...)]. Variadic,
  // so that two rows are not read as one comma expression.
  template <tree_node... R>
    requires(sizeof...(Row) == 0)
  constexpr each_node<S, T, K, R...> operator[](const R&... row) const {
    static_assert(sizeof...(R) == 1,
                  "crui: crui::each takes one row template. Put several widgets in one: "
                  "crui::each(tracks, &track::id, crui::row(a, b)).");
    return {rows, key, options, {row...}};
  }

  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, build_state& st) {
    static_assert(sizeof...(Row) == 1,
                  "crui: crui::each needs a row template: crui::each(tracks, &track::id, crui::label(...)).");
    static_assert((!any_storage<Row> && ...),
                  "crui: a row of crui::each cannot hold a node that keeps run-time storage yet: "
                  "crui::each builds its rows outside the tree's storage. Put that node outside the row template.");
    if (!each_view::start(parent, each_parts<Tree, Path...>::kind, descend<Path...>(Tree).rows)) st.ok = false;
    return parent;
  }
};

}  // namespace detail

// A row of the row template for each row of `rows`, named by the key `key`. See the top of this file.
//   crui::each(tracks, &track::id, row template)
//   crui::each(tracks, &track::id, {.on_row = &start, .selected = crui::bind(current)}, row template)
// crui::each(tracks, &track::id)[row template] builds the same node. One template for every form,
// so that a call has as few candidates to try as before the row template became an argument: the
// first argument after the key is the options in braces (`O` keeps its default), or the row template.
template <detail::row_source S, class T, class K, class O = detail::each_options<T, K>, class... R>
  requires std::same_as<typename S::value_type, T>
constexpr auto each(const S& rows, K T::* key, O&& first = {}, R&&... row_template) {
  static_assert(detail::row_key<K>,
                "crui: a key names one row, and is compared as a state compares its value. Give it a "
                "named type, `struct track_id { int value; };`, or an enum. To allow plain integers, "
                "set rules.raw_integer_state in the settings.");
  // Forwarding references, as the deleted fallback below has: for a row written in the call
  // (`crui::each(tracks, &track::id, crui::label({...}))`) the fallback would bind the temporary better
  // than a `const&` would, and win.
  using options_type = std::remove_cvref_t<O>;
  if constexpr (tree_node<options_type>) {
    static_assert(sizeof...(R) == 0,
                  "crui: the last argument of crui::each is its row template, one widget: "
                  "crui::each(tracks, &track::id, {...}, track_row).");
    return detail::each_node<S, T, K, options_type>{&rows, key, {}, {first}};
  } else if constexpr (!std::same_as<options_type, detail::each_options<T, K>>) {
    static_assert(false,
                  "crui: crui::each takes the options in braces, then the row template: "
                  "crui::each(tracks, &track::id, {...}, track_row).");
    return detail::each_node<S, T, K>{&rows, key, {}, {}};
  } else if constexpr (sizeof...(R) == 0) {
    return detail::each_node<S, T, K>{&rows, key, first, {}};
  } else {
    static_assert(sizeof...(R) == 1 && (tree_node<std::remove_cvref_t<R>> && ...),
                  "crui: the last argument of crui::each is its row template, one widget: "
                  "crui::each(tracks, &track::id, {...}, track_row).");
    // Built in one step, as each(rows, key, options)[row_template] would be in two.
    return detail::each_node<S, T, K, std::remove_cvref_t<R>...>{&rows, key, first, {row_template...}};
  }
}

template <class S, class M, class... O>
void each(const S&, M, O&&...) = delete(
    "crui: crui::each takes a crui::list and the member of its rows that holds the key: "
    "crui::each(tracks, &track::id, track_row).");

// ---- crui::each_visible ------------------------------------------------------------

namespace detail {

// Where a list stands in its window: a binding to a state of crui::length.
struct list_place {
  binding<length> state{};

  constexpr list_place() = default;
  template <class U>
  constexpr list_place(binding<U> b) : state{b.source, b.ops} {
    static_assert(std::same_as<U, length>,
                  "crui: .at follows how far the list has moved, a length. Bind a state of one: "
                  "`constinit crui::state pan{0 * crui::px};`, then .at = crui::bind(pan).");
  }
};

}  // namespace detail

// What crui::each_visible takes after the list, all of it:
// {.at = crui::bind(pan), .row_size = 128 * crui::px, .rows = 5}.
struct visible_options {
  detail::list_place at{};  // how far the list has moved: the row 0 starts this far above the window's top
  length row_size{};        // from the start of one row to the start of the next, in pixels
  int rows = 0;             // the rows that are kept: as many as the window shows at once, the cut ones too
};

namespace detail {

template <class S, class... Row>
struct visible_node;

}  // namespace detail

template <class S, class... Row>
inline constexpr bool detail::is_structural<detail::visible_node<S, Row...>> = true;

namespace detail {

// Whether the root of a row template says where it stands, which the window does.
template <class Node>
consteval bool places_itself(const Node& n) {
  if constexpr (requires { n.p.y; n.p.align; })
    return n.p.y.set || n.p.align.set;
  else
    return false;
}

// What a window needs of the list it shows and of its row template: one table for each
// crui::each_visible of a program. The logic is in visible_view, which is no template.
struct visible_kind {
  std::size_t (*size)(const void* rows);
  const void* (*at)(const void* rows, std::size_t i);  // row i of the list
  watcher_chain& (*watchers)(const void* rows);
  lv_obj_t* (*build)(lv_obj_t* outlet, const bool& ended);               // the widgets of one row, with no fields set yet; null without memory
  // Both set fields until `ended` is true: a handler of the row deleted the outlet.
  void (*apply)(lv_obj_t* widgets, const void* row, const bool& ended);  // sets the fields of a row
  void (*blank)(lv_obj_t* widgets, const bool& ended);  // sets the fields of a row that holds nothing
  const void* place;                                   // the state of .at
  source_ops_fn place_ops;
  std::int32_t row_size;
  std::int32_t kept;
};

// The list row that kept widget `slot` shows while `top` is the first row of the window: the
// one row of top, top + 1, ..., top + kept - 1 whose number leaves `slot` when divided by `kept`.
// So a row keeps its widget while it is in the window, and a move by one row refills one widget.
constexpr std::int64_t row_in_slot(std::int64_t top, std::int64_t slot, std::int64_t kept) {
  const std::int64_t ahead = ((slot - top) % kept + kept) % kept;
  return top + ahead;
}

// The first row of the window when the list has moved by `at`: the row that the window's top cuts.
constexpr std::int64_t top_row(std::int64_t at, std::int64_t row_size) {
  return at >= 0 ? at / row_size : -((-at + row_size - 1) / row_size);
}

// The block that crui::each_visible keeps for one window: it follows the list and the state the
// list's place is bound to. It lives on LVGL's heap as long as the widget that holds the rows:
// start() makes it, that widget's deletion frees it. Kept widget i is that widget's child
// first_ + i. No row is built or deleted after start(): a move sets the fields of a widget again.
class visible_view : list_watcher {
  struct place_node : watch_node {
    visible_view* self = nullptr;
  };
  place_node place_{};
  const visible_kind* kind_;
  const void* rows_;  // null once the list is gone
  lv_obj_t* outlet_;
  std::int32_t first_;
  std::int64_t at_ = 0;            // the list's place, as the state said it last
  std::int64_t top_ = 0;
  bool filled_ = false;            // false until the first show, and after a change of the list
  bool showing_ = false;           // a pass over the kept rows runs
  bool again_ = false;             // the place or the list changed during the pass
  bool* ended_ = nullptr;          // where the pass that runs reads that the window was deleted under it

  visible_view(const visible_kind& kind, const void* rows, lv_obj_t* outlet)
      : list_watcher{nullptr, &visible_view::follow},
        kind_(&kind),
        rows_(rows),
        outlet_(outlet),
        first_(static_cast<std::int32_t>(lv_obj_get_child_count(outlet))) {}

 public:
  // Builds the kept rows in `outlet`, the widget that holds the crui::each_visible, and follows
  // the list and its place from now on. False if LVGL had no memory; deleting `outlet` then
  // cleans up.
  static bool start(lv_obj_t* outlet, const visible_kind& kind, const void* rows) {
    void* memory = lv_malloc(sizeof(visible_view));
    if (memory == nullptr) return false;
    auto* self = ::new (memory) visible_view(kind, rows, outlet);
    if (lv_obj_add_event_cb(outlet, &visible_view::on_outlet_delete, LV_EVENT_DELETE, self) == nullptr) {
      self->~visible_view();
      lv_free(memory);
      return false;
    }
    // The list and the state are followed once every kept row is built: a handler of a row
    // that changes the list while the rows are made must not reach a window half made.
    bool ended = false;
    tell_of_the_end(self->ended_, ended);
    const bool built = self->build_rows(ended);
    if (ended) return false;  // a handler of a row deleted the outlet while its rows were made
    self->ended_ = nullptr;
    if (!built) return false;
    kind.watchers(rows).link(self);
    // The rows stand where the state says: a drag must not scroll them apart from it.
    lv_obj_set_scrollable(outlet, false);
    self->place_.self = self;
    self->place_.changed = &visible_view::on_place;
    kind.place_ops().watchers(kind.place).append(self->place_);
    on_place(self->place_);
    return true;
  }

 private:
  static void on_outlet_delete(lv_event_t* e) {
    auto* self = static_cast<visible_view*>(lv_event_get_user_data(e));
    if (self->ended_ != nullptr) *self->ended_ = true;
    if (self->rows_ != nullptr) self->kind_->watchers(self->rows_).unlink(self);
    watch_list::remove(self->place_);
    self->~visible_view();
    lv_free(self);
  }

  // The kept rows place themselves: the layout of the widget that holds them leaves them alone.
  bool build_rows(const bool& ended) {
    for (std::int32_t i = 0; i < kind_->kept; ++i) {
      lv_obj_t* w = kind_->build(outlet_, ended);
      if (ended || w == nullptr) return false;
      lv_obj_set_ignore_layout(w, true);
      kind_->blank(w, ended);
      if (ended) return false;
      lv_obj_set_hidden(w, true);
    }
    return true;
  }

  // The state is read here only: once it lets go of its watchers (crui::state::reset, or its end)
  // the window stays where it stood, also when the list changes afterwards.
  static void on_place(watch_node& n) {
    auto* self = static_cast<place_node&>(n).self;
    self->at_ = self->kind_->place_ops().number(self->kind_->place);
    self->show();
  }

  static bool follow(list_watcher* w, const list_change& c) {
    auto* self = static_cast<visible_view*>(w);
    if (c.kind == change_kind::changed) return self->show_again(static_cast<std::int64_t>(c.at));
    if (c.kind == change_kind::gone) self->rows_ = nullptr;
    self->filled_ = false;
    self->show();  // a handler of a row may delete the window: nothing of it is read afterwards
    return true;
  }

  // One row has new values: its widgets are set again if the window shows it. A handler of
  // the row that moves the list meanwhile waits until the row is set, as in show().
  bool show_again(std::int64_t row) {
    const std::int64_t ahead = row - top_;
    if (ahead < 0 || ahead >= kind_->kept) return true;
    const std::int64_t slot = row % kind_->kept;
    bool ended = false;
    tell_of_the_end(ended_, ended);
    showing_ = true;
    again_ = false;
    kind_->apply(lv_obj_get_child(outlet_, first_ + static_cast<std::int32_t>(slot)), value_at(row), ended);
    if (ended) return true;
    ended_ = nullptr;
    showing_ = false;
    if (again_) show();
    return true;
  }

  // The row that goes while the views hear of it is still in the list: the window leaves it out.
  std::size_t going() const { return kind_->watchers(rows_).going(); }

  std::int64_t size() const {
    if (rows_ == nullptr) return 0;
    return static_cast<std::int64_t>(kind_->size(rows_)) - (going() == watcher_chain::no_row ? 0 : 1);
  }

  const void* value_at(std::int64_t row) const {
    const auto at = static_cast<std::size_t>(row);
    return kind_->at(rows_, at >= going() ? at + 1 : at);
  }

  // Shows the kept rows. Setting a field may run a handler of the row that moves the list: the
  // pass that runs is then finished and one more follows, with the place of then. While the
  // window reads rows the list must not change: a row that goes would take its fields from under
  // the widgets that are being set, and the list's own precondition says so. A handler may also
  // delete the window: the pass then ends at once and reads nothing of it any more.
  void show() {
    again_ = true;
    if (showing_) return;
    bool ended = false;
    tell_of_the_end(ended_, ended);
    showing_ = true;
    watcher_chain* const chain = rows_ != nullptr ? &kind_->watchers(rows_) : nullptr;
    const bool held_before = chain != nullptr && chain->hold();
    while (!ended && again_) {
      again_ = false;
      show_once(ended);
    }
    if (chain != nullptr) chain->release(held_before);
    if (ended) return;
    ended_ = nullptr;
    showing_ = false;
  }

  // Puts each kept widget where its row stands, and sets its fields if it shows another row
  // than before. A widget whose row the list does not have is hidden.
  void show_once(const bool& ended) {
    const std::int64_t at = at_;
    const std::int64_t top = top_row(at, kind_->row_size);
    for (std::int32_t slot = 0; slot < kind_->kept; ++slot) {
      const std::int64_t row = row_in_slot(top, slot, kind_->kept);
      const bool same = filled_ && row == row_in_slot(top_, slot, kind_->kept);
      show_slot(lv_obj_get_child(outlet_, first_ + slot), row, same, at, ended);
      if (ended) return;
    }
    top_ = top;
    filled_ = true;
  }

  void show_slot(lv_obj_t* w, std::int64_t row, bool same, std::int64_t at, const bool& ended) {
    if (row < 0 || row >= size()) return hide(w, ended);
    if (!same) kind_->apply(w, value_at(row), ended);
    if (ended) return;
    lv_obj_set_hidden(w, false);
    lv_obj_set_y(w, static_cast<std::int32_t>(row * kind_->row_size - at));
  }

  // A text of a row is shown where it lies, with no copy: a widget that shows no row any more
  // lets go of it, because the row may end.
  void hide(lv_obj_t* w, const bool& ended) {
    if (lv_obj_is_hidden(w)) return;
    kind_->blank(w, ended);  // sets fields, as apply() does: a handler may delete the window
    if (ended) return;
    lv_obj_set_hidden(w, true);
  }
};

// The table of one crui::each_visible: the node at Path of `Tree`.
template <const auto& Tree, std::size_t... Path>
struct visible_parts {
  static constexpr const auto& node = descend<Path...>(Tree);
  using source = std::remove_cvref_t<decltype(*node.rows)>;
  static constexpr std::size_t row_ids = ids_in(descend<Path..., 0>(Tree)).size();

  static_assert(!is_null(node.options.at.state.source),
                "crui: crui::each_visible needs the state its list's place follows: "
                "crui::each_visible(entries, {.at = crui::bind(pan), .row_size = 128 * crui::px, .rows = 5}, row).");
  static_assert(LV_COORD_IS_PX(node.options.row_size.raw()) && node.options.row_size.raw() > 0,
                "crui: .row_size of crui::each_visible is the way from one row to the next, in pixels and "
                "more than none: .row_size = 128 * crui::px.");
  static_assert(!places_itself(descend<Path..., 0>(Tree)),
                "crui: the window of crui::each_visible places its rows, from its top downward: the row template's "
                "own widget sets no .y and no .align. Put that widget in a crui::group and give the group to "
                "crui::each_visible.");
  static_assert(std::default_initializable<typename source::value_type>,
                "crui: a kept widget of crui::each_visible that shows no row shows an empty one, so the row type "
                "is made without arguments. Give its members default values.");
  static_assert(node.options.rows > 0,
                "crui: .rows of crui::each_visible is how many rows are kept: as many as the window shows at "
                "once, the ones its edges cut too. Give it: .rows = 5.");

  static std::size_t size(const void* rows) { return static_cast<const source*>(rows)->size(); }
  static const void* at(const void* rows, std::size_t i) { return &(*static_cast<const source*>(rows))[i]; }
  static watcher_chain& watchers(const void* rows) { return list_access::watchers(*static_cast<const source*>(rows)); }

  static lv_obj_t* build_row(lv_obj_t* outlet, const bool& ended) {
    const outside_pages_while counted_by_the_data;
    std::array<lv_obj_t*, row_ids + 1> ids{};  // a row keeps no ids: see crui::row_view
    build_state st{.next_id = ids.data(), .flag = &ended};
    lv_obj_t* w = build<Tree, Path..., 0>(outlet, st);
    if (ended) return nullptr;
    if (w != nullptr && !st.ok) {
      lv_obj_delete(w);
      return nullptr;
    }
    return w;
  }

  static void apply(lv_obj_t* w, const void* row, const bool& ended) { apply_row<Tree, Path..., 0>(w, row, ended); }

  // A row that holds nothing, for a kept widget with no row: its texts outlive every row.
  static void blank(lv_obj_t* w, const bool& ended) {
    static const typename source::value_type nothing{};
    apply_row<Tree, Path..., 0>(w, &nothing, ended);
  }

  static constexpr visible_kind kind{&size,
                                     &at,
                                     &watchers,
                                     &build_row,
                                     &apply,
                                     &blank,
                                     node.options.at.state.source,
                                     node.options.at.state.ops,
                                     node.options.row_size.raw(),
                                     node.options.rows};
};

template <class S, class... Row>
struct visible_node {
  const S* rows;
  visible_options options;
  detail::kids<Row...> kids{};

  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, build_state& st) {
    static_assert((!any_storage<Row> && ...),
                  "crui: a row of crui::each_visible cannot hold a node that keeps run-time storage yet: "
                  "its rows are built outside the tree's storage. Put that node outside the row template.");
    if (!visible_view::start(parent, visible_parts<Tree, Path...>::kind, descend<Path...>(Tree).rows)) st.ok = false;
    return parent;
  }
};

}  // namespace detail

// The rows of a list that a window shows, and no more: a long list costs the widgets of a few
// rows. The list stands where a state says, and a row that comes into the window takes the
// widgets of one that left it.
//   constinit crui::state pan{0 * crui::px};
//   crui::each_visible(entries, {.at = crui::bind(pan), .row_size = 128 * crui::px, .rows = 5}, entry_row)
// The widget that holds it is the window; the rows stand from its top downward, row 0 at -pan.
// Moving the state moves the list: crui::animate(pan, 256 * crui::px, 220 * crui::ms).
template <detail::row_source S, class Row>
  requires tree_node<std::remove_cvref_t<Row>>
constexpr detail::visible_node<S, std::remove_cvref_t<Row>> each_visible(const S& rows, visible_options options,
                                                                        Row&& row_template) {
  // A forwarding reference, as the deleted fallback below has: for a row written in the call the
  // fallback would bind the temporary better than a `const&` would, and win.
  return {&rows, options, {row_template}};
}

template <class S, class... A>
void each_visible(const S&, visible_options, A&&...) = delete(
    "crui: crui::each_visible takes a crui::list, its options in braces and one row template, a widget: "
    "crui::each_visible(entries, {.at = crui::bind(pan), .row_size = 128 * crui::px, .rows = 5}, entry_row).");

template <class S, class R>
void each_visible(const S&, R&&) = delete(
    "crui: crui::each_visible needs its options before the row template: where the list stands, how far "
    "one row is from the next, and how many rows are kept: "
    "crui::each_visible(entries, {.at = crui::bind(pan), .row_size = 128 * crui::px, .rows = 5}, entry_row).");

}  // namespace crui
