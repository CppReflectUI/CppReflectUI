#pragma once

// The rule "what a finger presses is large enough": the compiler walks a constexpr tree and works out the least width
// and height of every widget that takes a press, from its properties, its style, its look and the program's theme. One
// that is smaller than crui::touch_target is an error, and so is one whose least size it cannot work out, until the
// code says it or gives a reason (crui::touch_unchecked in crui/style.hpp). docs/touch-size.md is the page for users.
//
// A walk of its own and not a part of the one of crui/detail/contrast.hpp: that one leaves out what holds no text, and
// goes through a widget again for every state and every ground. This one sees each widget once in each theme.
//
// Every file reads this header, so it costs every file: nothing here is evaluated where it is read, and the text of an
// error is made only for a tree that has one.

#include <crui/detail/contrast.hpp>
#include <crui/detail/kids.hpp>
#include <crui/detail/mode_look.hpp>
#include <crui/detail/settings.hpp>
#include <crui/detail/theme_styles.hpp>
#include <crui/style.hpp>

#include <lvgl/lvgl.h>

#include <cstddef>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>

namespace crui {

namespace detail::touch {

template <class>
consteval length default_target() {
  return length::px(48);
}

}  // namespace detail::touch

// The least width and height of what a finger presses. 48 px is 9 mm on a panel of 5.3 px a millimetre (Material Design
// and Signal, docs/research/device-ui.md); the compiler does not know the panel, so a program for a denser one says it
// once, in the header that every file with a tree includes:
//
//   template <> inline constexpr auto crui::touch_target<crui::override> = tok.size.target;
template <class T = override>
inline constexpr length touch_target = detail::touch::default_target<T>();

namespace detail::touch {

// ---- what the properties and the styles of a widget say about its size ------------------------

// Numbers as LVGL keeps them, so that a percentage and LV_SIZE_CONTENT are among them. Below all of LVGL's:
inline constexpr int unset = -(1 << 30);
inline constexpr int moving = unset + 1;  // it follows a state

struct measure {
  int width = unset, min_width = unset, max_width = unset, left = unset, right = unset;
  int height = unset, min_height = unset, max_height = unset, top = unset, bottom = unset;
  int border = unset, grow = unset, flow = unset, layout = unset, reach = unset;
  bool unchecked = false;  // crui::touch_unchecked
};
using said = int measure::*;

struct prop_meaning {
  lv_style_prop_t prop;
  said what;
};
inline constexpr prop_meaning prop_meanings[] = {
    {LV_STYLE_WIDTH, &measure::width},         {LV_STYLE_MIN_WIDTH, &measure::min_width},
    {LV_STYLE_MAX_WIDTH, &measure::max_width}, {LV_STYLE_HEIGHT, &measure::height},
    {LV_STYLE_MIN_HEIGHT, &measure::min_height}, {LV_STYLE_MAX_HEIGHT, &measure::max_height},
    {LV_STYLE_PAD_LEFT, &measure::left},       {LV_STYLE_PAD_RIGHT, &measure::right},
    {LV_STYLE_PAD_TOP, &measure::top},         {LV_STYLE_PAD_BOTTOM, &measure::bottom},
    {LV_STYLE_BORDER_WIDTH, &measure::border}, {LV_STYLE_FLEX_GROW, &measure::grow},
    {LV_STYLE_FLEX_FLOW, &measure::flow},      {LV_STYLE_LAYOUT, &measure::layout},
};

consteval void put(measure& m, const lv_style_t* style) {
  for (auto at = static_cast<const lv_style_const_prop_t*>(style->values_and_props); at->prop != LV_STYLE_PROP_INV; ++at)
    for (const prop_meaning& p : prop_meanings)
      if (p.prop == at->prop) m.*p.what = at->value.num;
}

template <class A, class V>
consteval int number_of(const A& a, const V& value) {
  return a.follows == follows_nothing ? static_cast<int>(lower(value)) : moving;
}
template <class A>
consteval void put_value(int& to, const A& a) {
  if (a.set) to = number_of(a, a.v.v0);
}

// The members of crui::style that say something here, a wide shorthand before a narrow one before a long form: the
// later wins, as in with_long_forms.
struct member_meaning {
  std::meta::info member;
  said what;
};
template <class S>
inline constexpr member_meaning member_meanings[] = {
    {^^S::pad_all, &measure::left},          {^^S::pad_all, &measure::right},          {^^S::pad_all, &measure::top},
    {^^S::pad_all, &measure::bottom},        {^^S::pad_hor, &measure::left},           {^^S::pad_hor, &measure::right},
    {^^S::pad_ver, &measure::top},           {^^S::pad_ver, &measure::bottom},         {^^S::pad_left, &measure::left},
    {^^S::pad_right, &measure::right},       {^^S::pad_top, &measure::top},            {^^S::pad_bottom, &measure::bottom},
    {^^S::width, &measure::width},           {^^S::min_width, &measure::min_width},    {^^S::max_width, &measure::max_width},
    {^^S::height, &measure::height},         {^^S::min_height, &measure::min_height},  {^^S::max_height, &measure::max_height},
    {^^S::border_width, &measure::border},   {^^S::layout, &measure::layout},
};

template <class P>
consteval void put_size(measure& m, const P& s) {
  if (!s.size.set) return;
  m.width = number_of(s.size, s.size.v.v0);
  m.height = number_of(s.size, s.size.v.v1);
}
// An LVGL built without flex has neither of the two.
template <class P>
consteval void put_flex(measure& m, const P& s) {
  if constexpr (requires { s.flex_flow; }) {
    put_value(m.flow, s.flex_flow);
    put_value(m.grow, s.flex_grow);
  }
}

template <class S>
consteval void put_style(measure& m, const S& s) {
  put_size(m, s);
  template for (constexpr member_meaning p : member_meanings<S>) put_value(m.*p.what, s.[:p.member:]);
  put_flex(m, s);
}

consteval void put_layers(measure& m, style_layers layers) {
  for (const style_layer& l : layers.list()) {
    if (l.selector == LV_PART_MAIN) put(m, l.style);
    m.unchecked = m.unchecked || l.selector == touch_unchecked_selector;
  }
}

// ---- what LVGL gives a kind of widget ---------------------------------------------------------

// The size that a widget has when nothing says one, from its class, and how far its touch area reaches beyond it. LVGL
// sets them in C; tests/touch_size.cpp compares them with a running LVGL.
struct lvgl_size {
  const char* kind;
  int width;
  int height;
  int reach = 0;
};
inline constexpr int dpi = LV_DPI_DEF;
inline constexpr int its_content = LV_SIZE_CONTENT;
consteval int dpx(int n) { return LV_DPX_CALC(dpi, n); }

// Every kind that is pressed by nature, then boxes. Any other is as large as its content.
inline constexpr lvgl_size lvgl_sizes[] = {
    {"button", its_content, its_content},    {"slider", dpi * 2, dpi / 10, dpx(8)}, {"switch", dpi * 4 / 10, dpi * 4 / 17},
    {"checkbox", its_content, its_content},  {"dropdown", dpi, its_content},            {"roller", its_content, dpi},
    {"textarea", dpi * 2, dpi},      {"spinbox", dpi, its_content},             {"arc", dpi, dpi, dpi / 10},
    {"imagebutton", its_content, its_content},
    {"obj", dpi, dpi},
};
inline constexpr std::size_t pressed_kinds = 10;

consteval std::size_t row_of_kind(std::string_view kind) {
  std::size_t i = 0;
  while (i < std::size(lvgl_sizes) && kind != lvgl_sizes[i].kind) ++i;
  return i;
}
template <fixed W>
inline constexpr std::size_t kind_row = row_of_kind(W.sv());

// The most that LVGL's own theme puts between the edge of a widget and what it holds, on each side.
inline constexpr int lvgl_pad = dpx(24);
inline constexpr int lvgl_border = dpx(2);

// What theme L gives every widget of a kind, over what its class gives.
template <fixed W, class L>
consteval measure read_kind() {
  measure m{.width = its_content, .height = its_content, .reach = 0};
  if constexpr (kind_row<W> < std::size(lvgl_sizes)) {
    constexpr const lvgl_size& row = lvgl_sizes[kind_row<W>];
    m.width = row.width, m.height = row.height, m.reach = row.reach;
  }
  if constexpr (L::count != 0) {
    const theme_entry* const entries = theme_access::first(L::theme);
    const std::meta::info widgets = widget_classes<typename L::later>::of(W.sv());
    for (std::size_t i = 0; i < theme_access::count(L::theme); ++i)
      if (entries[i].selector == LV_PART_MAIN && std::meta::reflect_constant(entries[i].widget) == widgets) put(m, entries[i].style);
  }
  return m;
}
template <fixed W, class L>
inline constexpr measure measure_of_kind = read_kind<W, L>();

// What theme number `mode` gives, or the last one: see look_in in crui/detail/contrast.hpp.
template <fixed W, class Looks>
consteval measure kind_in(std::size_t mode) {
  measure out;
  template for (constexpr auto i : indices<Looks::count>)
    if (i <= mode) out = measure_of_kind<W, typename Looks::template at<i>>;
  return out;
}

// ---- a widget ---------------------------------------------------------------------------------

struct finding;

struct findings {
  static constexpr int most = 32;  // more than anyone reads in one error
  finding* bad = nullptr;  // room for `most`, or null to know only whether there is one
  int count = 0;
  int target = 0;
  std::size_t mode = 0;   // the theme that is walked, and the mode of a mode look
  std::size_t modes = 1;  // how many a mode look has
};

// What the start of a factory (start_style) gives, over the theme.
consteval void put_start(measure& m, start how) {
  constexpr int all = LV_PCT(100);
  if (how == start::group) m = {.width = all, .left = 0, .right = 0, .height = all, .top = 0, .bottom = 0, .border = 0, .reach = 0};
  if (how == start::row || how == start::column) m.flow = how == start::column;
}

template <class P>
consteval void put_look(measure& m, findings& f, const P& p) {
  if (!p.look.set) return;
  const mode_object& look = *p.look.v.v0.object;
  if (look.modes > f.modes) f.modes = look.modes;
  for (std::size_t k = 0; k < look.per; ++k)
    if (look.at(f.mode, k).selector == LV_PART_MAIN) put(m, look.at(f.mode, k).style);
}

// The properties of the widget itself, which LVGL ranks above every style, in the order in which they are set.
template <class P>
consteval void put_props(measure& m, const P& p) {
  put_value(m.height, p.content_height);  // and the padding, which is at least none
  put_value(m.width, p.content_width);
  put_value(m.reach, p.ext_click_area);
  put_flex(m, p);
  put_value(m.height, p.height);
  if constexpr (requires { p.one_line; }) {
    if (p.one_line.set) m.height = its_content;  // lv_textarea_set_one_line sets it
  }
  put_size(m, p);
  put_value(m.width, p.width);
}

template <class Looks, fixed W>
consteval measure measure_of(findings& f, const kept<W>& p, start how) {
  measure m = kind_in<W, Looks>(f.mode);
  put_start(m, how);
  put_look(m, f, p);
  if (p.style.has) {
    put_style(m, p.style.value);
    put_layers(m, p.style.value.layers);
  }
  put_props(m, p);
  return m;
}

// ---- the least size ---------------------------------------------------------------------------

inline constexpr int far = 1 << 28;  // as wide as the screen, whose size the compiler does not know
inline constexpr int none = -1;

enum class doubt { sure, content, state, grown, screen, parent, limited };  // in the order of `reasons`

// The least length of one side in pixels, and why it may be more.
struct side {
  int least;
  doubt why = doubt::sure;
};

// What a widget has inside for its children, as far as it is known: a least length, `far` or `none`.
struct room {
  int width = far;
  int height = far;
  int flow = unset;  // of its flex layout
};

// The length that `v`, a number of LVGL's, stands for in a widget with `inside` pixels.
consteval side length_of(int v, int inside, int padding) {
  if (v == unset || v == moving) return {0, doubt::state};
  if (LV_COORD_IS_PX(v)) return {v};
  if (!LV_COORD_IS_PCT(v)) return {padding, doubt::content};
  constexpr int whole = 100;
  const int percent = LV_COORD_GET_PCT(v);
  if (inside == none) return {0, doubt::parent};
  if (inside == far) return percent >= whole ? side{far} : side{0, doubt::screen};
  return {inside * percent / whole, doubt::parent};
}

// The numbers of one direction.
struct along {
  int size, least, most, before, after;
};

consteval int or_none(int v) { return v == unset || v == moving ? 0 : v; }

consteval side side_of(const along& a, int border, int inside, bool grown) {
  const int padding = or_none(a.before) + or_none(a.after) + 2 * or_none(border);
  side out = grown ? side{0, doubt::grown} : length_of(a.size, inside, padding < 0 ? 0 : padding);
  if (a.most != unset) {
    const side most = length_of(a.most, inside, 0);
    if (most.least < out.least) out = {most.least, most.why == doubt::sure ? doubt::sure : doubt::limited};
  }
  if (a.least != unset) {
    const side least = length_of(a.least, inside, 0);
    if (least.least > out.least) out.least = least.least;
  }
  return out;
}

consteval int or_lvgl(int v, int lvgl) { return v == unset ? lvgl : v; }

consteval bool is_known(const side& length) { return length.why != doubt::content && length.why != doubt::state && length.least != 0; }
consteval bool moves(const along& a, int border) { return a.before == moving || a.after == moving || border == moving; }

// What `length` leaves inside a widget.
consteval int inside_of(const along& a, int border, const side& length) {
  if (length.least == far) return far;
  if (!is_known(length) || moves(a, border)) return none;
  const int left = length.least - or_lvgl(a.before, lvgl_pad) - or_lvgl(a.after, lvgl_pad) - 2 * or_lvgl(border, lvgl_border);
  return left < 0 ? 0 : left;
}

struct box {
  along across, down;
  side width, height;
};

consteval box box_of(const measure& m, const room& in) {
  const bool grows = m.grow != unset && m.grow != 0 && in.flow != unset;
  const bool in_a_column = in.flow != unset && (in.flow & 1) != 0;  // LV_FLEX_FLOW_COLUMN and its variants
  box b{.across = {m.width, m.min_width, m.max_width, m.left, m.right}, .down = {m.height, m.min_height, m.max_height, m.top, m.bottom}, .width = {}, .height = {}};
  b.width = side_of(b.across, m.border, in.width, grows && !in_a_column);
  b.height = side_of(b.down, m.border, in.height, grows && in_a_column);
  return b;
}

consteval room room_in(const measure& m, const box& b) {
  const int flow = m.flow == unset && m.layout != unset && m.layout > 0 ? 0 : m.flow;
  return {inside_of(b.across, m.border, b.width), inside_of(b.down, m.border, b.height), flow == moving ? 0 : flow};
}

// ---- what is found ----------------------------------------------------------------------------

struct finding {
  std::string_view kind, id;
  const char* words;
  side width, height;
  int reach;

  consteval bool reads_as(const finding& o) const {
    return kind == o.kind && id == o.id && std::string_view(words) == o.words && width.least == o.width.least &&
           height.least == o.height.least && reach == o.reach;
  }
};

consteval void add(findings& f, const finding& found) {
  if (f.bad == nullptr) {
    f.count = 1;
    return;
  }
  for (int i = 0; i < f.count; ++i)
    if (f.bad[i].reads_as(found)) return;
  if (f.count < findings::most) f.bad[f.count++] = found;
}

consteval bool any_set(const auto&... p) { return (p.set || ...); }

// Whether a finger that presses the widget does something: it has a handler of a press, or a kind that a press moves.
template <fixed W>
consteval bool takes_press(const kept<W>& p) {
  if (p.clickable.set && p.clickable.follows == follows_nothing && !lower(p.clickable.v.v0)) return false;
  return kind_row<W> < pressed_kinds || any_set(p.checkable, p.on_clicked, p.on_short_clicked, p.on_single_clicked, p.on_double_clicked, p.on_triple_clicked,
                                                p.on_long_pressed, p.on_long_pressed_repeat, p.on_pressed, p.on_pressing, p.on_released);
}

// The text that names a widget: its own, or the first one in it.
template <class N>
consteval const char* words_in(const N& n) {
  const char* words = contrast::no_words;
  if constexpr (is_node<N>) words = contrast::words_of(n);
  if constexpr (requires { n.kids; }) {
    template for (constexpr auto m : contrast::kids_in<N>)
      if (*words == 0) words = words_in(n.kids.[:m:]);
  }
  return words;
}

template <class N>
consteval void judge(findings& f, const N& n, const measure& m, const box& b) {
  const int reach = or_none(m.reach);
  if (b.width.least + 2 * reach >= f.target && b.height.least + 2 * reach >= f.target) return;
  if (f.bad == nullptr) return add(f, {});
  add(f, {N::kind.sv(), n.id(), words_in(n), b.width, b.height, reach});
}

// ---- the walk ---------------------------------------------------------------------------------

template <class Looks, class N>
consteval void walk(findings& f, const N& n, const room& in);

template <class Looks, class N>
consteval void walk_kids(findings& f, const N& n, const room& in) {
  template for (constexpr auto m : contrast::kids_in<N>) walk<Looks>(f, n.kids.[:m:], in);
}

// A page of another file is checked in its own file.
template <class Looks, class N>
consteval void walk_arms(findings& f, const N& n, const room& in) {
  template for (constexpr auto m : kid_members<std::remove_cvref_t<decltype(n.arms)>>) {
    const auto& arm = n.arms.[:m:];
    if constexpr (requires { arm.tree->kids; }) walk<Looks>(f, *arm.tree, in);
  }
}

template <class Looks, class N>
consteval void walk_widget(findings& f, const N& n, const room& in) {
  const bool pressed = takes_press<N::kind>(n.p);
  if (!pressed && contrast::kids_in<N>.size() == 0) return;
  const measure m = measure_of<Looks, N::kind>(f, n.p, n.how);
  if (m.unchecked) return;
  const box b = box_of(m, in);
  if (pressed) judge(f, n, m, b);
  if constexpr (contrast::kids_in<N>.size() != 0) walk_kids<Looks>(f, n, room_in(m, b));
}

template <class Looks, class N>
consteval void walk(findings& f, const N& n, const room& in) {
  if constexpr (is_node<N>) walk_widget<Looks>(f, n, in);
  else if constexpr (requires { n.arms; }) walk_arms<Looks>(f, n, in);
  else if constexpr (requires { n.kids; }) walk_kids<Looks>(f, n, in);
}

template <class Looks, class N>
consteval void find(findings& f, const N& n) {
  f.modes = Looks::count;  // a mode look in the tree may say more
  for (f.mode = 0; f.mode < f.modes; ++f.mode) walk<Looks>(f, n, {});
}

// ---- the message ------------------------------------------------------------------------------

// Templates, so that only a tree with a problem pays for its text.

consteval std::string pixels(std::integral auto n) { return decimal(static_cast<std::size_t>(n < 0 ? 0 : n)) + " px"; }

consteval std::string named(const auto& f) {
  const std::string what = "the " + str(f.kind);
  if (!f.id.empty()) return what + " '" + str(f.id) + "'";
  if (*f.words == 0) return what;
  return contrast::is_icon(f.words) ? what + " that shows an icon" : what + " '" + f.words + "'";
}

// Why the compiler knows no more than the least length of a side; empty where it knows the length.
inline constexpr const char* reasons[] = {
    "",
    " depends on what it holds",
    " follows a state",
    " is what a row or a column has left (.flex_grow)",
    " is a part of the screen's",
    " is a part of its parent's",
    " has a limit that is not known (.max_width, .max_height)",
};

consteval std::string about(std::string_view name, const auto& s) {
  const std::string start = "its " + str(name);
  return s.why == doubt::sure ? start + " is " + pixels(s.least) : start + reasons[static_cast<std::size_t>(s.why)];
}

consteval std::string about_both(const auto& f) {
  if (f.width.why == doubt::content && f.height.why == doubt::content) return "its width and its height depend on what it holds";
  return about("width", f.width) + " and " + about("height", f.height);
}

// What to do about a widget that is too small, where `missing` pixels are.
consteval std::string larger(std::integral auto missing, std::integral auto reach) {
  return "Give it a larger .size, or let the finger press around it: .ext_click_area = " +
         decimal(static_cast<std::size_t>(reach + (missing + 1) / 2)) + ". ";
}
consteval std::string stated(std::integral auto target) {
  return "Say its size, .size = {96 * crui::px, " + decimal(static_cast<std::size_t>(target)) +
         " * crui::px}, or the least one: .min_width and .min_height in its style, its look or its theme. ";
}

// What is wrong: the side that is too short, or both.
consteval std::string sides_of(const auto& f, std::integral auto in_width, std::integral auto in_height) {
  if (in_width > 0 && in_height > 0) return about_both(f);
  return in_width > 0 ? about("width", f.width) : about("height", f.height);
}

consteval bool is_sure(const auto& s, std::integral auto missing) { return missing > 0 && s.why == doubt::sure; }

consteval std::string message(const auto& f, std::integral auto target) {
  const auto in_width = target - f.width.least - 2 * f.reach, in_height = target - f.height.least - 2 * f.reach;
  const bool too_small = is_sure(f.width, in_width) || is_sure(f.height, in_height);
  const std::string start = too_small ? "crui: " + named(f) + " is too small for a finger: "
                                      : "crui: the compiler cannot tell whether " + named(f) + " is large enough for a finger: ";
  const std::string sides = sides_of(f, in_width, in_height);
  const std::string around = f.reach == 0 ? "" : ", with " + pixels(f.reach) + " around it that take the finger too";
  return start + sides + around + ". What a finger presses is at least " + decimal(static_cast<std::size_t>(target)) + " by " + pixels(target) +
         " (crui::touch_target). " + (too_small ? larger(in_width > in_height ? in_width : in_height, f.reach) : stated(target)) +
         "If it must stay so, say why: .style = ... | crui::touch_unchecked<\"sixteen keys share a small face\">.";
}

template <class Looks, class N>
consteval std::string messages(const N& n, int target) {
  finding bad[findings::most]{};
  findings f{.bad = bad, .target = target};
  find<Looks>(f, n);
  std::string all;
  for (int i = 0; i < f.count; ++i) all += (i == 0 ? "" : "\n") + message(bad[i], target);
  return all;
}

// The target of the program in pixels: a length, or a token that holds one.
template <class T>
consteval int target_of(const T& target) {
  int raw = 0;
  if constexpr (std::convertible_to<const T&, length>) raw = length(target).raw();
  else raw = styled<length>(target).raw();
  if (!LV_COORD_IS_PX(raw) || raw <= 0)
    fail("crui: crui::touch_target is a number of pixels, the least width and height of what a finger presses: "
         "template <> inline constexpr auto crui::touch_target<crui::override> = tok.size.target;");
  return raw;
}

// Variables, so that the compiler walks the tree once: a call with constant arguments in a template is worked out twice.
template <class Program>
inline constexpr int target_px = target_of(touch_target<Program>);

template <class Looks, const auto& Tree, class Program>
consteval bool is_large_enough() {
  findings f{.target = target_px<Program>};
  find<Looks>(f, Tree);
  return f.count == 0;
}
template <class Looks, const auto& Tree, class Program>
inline constexpr bool large_enough = is_large_enough<Looks, Tree, Program>();

// Every widget of the tree that is too small, one message a line; empty when there is none.
template <const auto& Tree, class Program>
consteval std::string_view problems() {
  if constexpr (!project<Program>.rules.small_touch_targets) {
    using looks = contrast::looks_of<contrast::program_themes<Program>>;
    if constexpr (!large_enough<looks, Tree, Program>)
      return std::define_static_string(messages<looks>(Tree, target_px<Program>));
  }
  return {};
}

// Worked out once for a tree, wherever it is mounted.
template <const auto& Tree, class Program = override>
inline constexpr std::string_view too_small = problems<Tree, Program>();

}  // namespace detail::touch

}  // namespace crui
