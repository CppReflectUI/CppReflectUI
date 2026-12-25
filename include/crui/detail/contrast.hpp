#pragma once

// The rule "every text can be read": the compiler walks a constexpr tree, carries the ground and the text colour
// downward, and compares them where text is drawn, at rest and in each state that a style names, in each theme the
// program declares. What it asks is WCAG 2.2: 4.5 to 1 for text (1.4.3), 3 to 1 for an icon (1.4.11). A pair it
// cannot work out is an error too, until the code states it (crui::text_ground, crui::contrast_unchecked in
// crui/style.hpp). docs/contrast.md is the page for users.
//
// Every file reads this header, so it costs every file: nothing here is evaluated where it is read, no member is
// found by reflection, and the text of an error is made only for a tree that has one.

#include <crui/detail/kids.hpp>
#include <crui/detail/lvgl_look.hpp>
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

namespace crui::detail::contrast {

inline constexpr double enough = 4.5;       // WCAG 2.2, 1.4.3
inline constexpr double enough_icon = 3.0;  // WCAG 2.2, 1.4.11

inline constexpr int unset = -1;
inline constexpr int unknown = -2;  // set, and not a constant the rule can work with
inline constexpr int solid = 255;
inline constexpr int black = 0;
inline constexpr int white = 0xffffff;

// Why a pair cannot be worked out.
enum doubt : unsigned {
  sure = 0,
  bound_text = 1,
  marked_text = 2,
  bound_ground = 4,
  picture = 8,
  gradient = 16,
  beside = 32,
  faded = 64,
  tinted = 128,
  moving = 256,
  other_ground = 512,  // no doubt about a text: a page of another file stands on a ground that is not the screen's
};

// ---- what a style says -----------------------------------------------------------------------

// `far` is the other end of a gradient, or of a ground that the code states as a range. `shade` is how much black
// LVGL mixes into the widget and all it holds. `moved` is set for a widget that a style places.
struct paint {
  int text = unset, text_opa = unset, ground = unset, far = unset, opa = unset, grad = unset, image = unset, fade = unset;
  int shade = unset, layout = unset, moved = unset;
  bool stated = false;  // the ground is what crui::text_ground says
  bool skip = false;    // crui::contrast_unchecked

  consteval bool empty() const {
    return !draws() && !colours() && fade == unset && shade == unset && layout == unset && moved == unset;
  }
  consteval bool colours() const { return text != unset || text_opa != unset || far != unset || grad != unset; }
  consteval bool draws() const { return ground != unset || opa != unset || image != unset; }
};
using said = int paint::*;

consteval int bits(lv_color_t c) { return c.red << 16 | c.green << 8 | c.blue; }

// How much black a .recolor_opa mixes in: none takes away what a theme gave, more is a colour the rule does not know.
consteval void put_recolor(paint& p, int opacity) {
  if (opacity != 0) p.shade = unknown;
  else if (p.shade == unset) p.shade = 0;
}

struct prop_meaning {
  lv_style_prop_t prop;
  said what;
  int plain;  // the value with which the property changes nothing here; `unknown`: the value is taken as it is
};
inline constexpr prop_meaning prop_meanings[] = {
    {LV_STYLE_TEXT_COLOR, &paint::text, unknown},    {LV_STYLE_TEXT_OPA, &paint::text_opa, unknown},
    {LV_STYLE_BG_COLOR, &paint::ground, unknown},    {LV_STYLE_BG_OPA, &paint::opa, unknown},
    {LV_STYLE_BG_GRAD_COLOR, &paint::far, unknown},  {LV_STYLE_BG_GRAD_DIR, &paint::grad, unknown},
    {LV_STYLE_OPA, &paint::fade, unknown},           {LV_STYLE_LAYOUT, &paint::layout, unknown},
    {LV_STYLE_BG_GRAD, &paint::grad, unset},         {LV_STYLE_BG_IMAGE_SRC, &paint::image, unset},
    {LV_STYLE_BG_MAIN_OPA, &paint::grad, solid},     {LV_STYLE_BG_GRAD_OPA, &paint::grad, solid},
    {LV_STYLE_OPA_LAYERED, &paint::fade, solid},
    {LV_STYLE_COLOR_FILTER_DSC, &paint::shade, unset}, {LV_STYLE_BLEND_MODE, &paint::shade, LV_BLEND_MODE_NORMAL},
    {LV_STYLE_ALIGN, &paint::moved, unset},          {LV_STYLE_X, &paint::moved, unset},
    {LV_STYLE_Y, &paint::moved, unset},              {LV_STYLE_TRANSLATE_X, &paint::moved, unset},
    {LV_STYLE_TRANSLATE_Y, &paint::moved, unset},
};

consteval bool is_colour(said what) { return what == &paint::text || what == &paint::ground || what == &paint::far; }

consteval void put_one(paint& p, const lv_style_const_prop_t& given) {
  for (const prop_meaning& m : prop_meanings) {
    if (m.prop != given.prop) continue;
    if (m.plain == unset) p.*m.what = unknown;  // a picture, a gradient of several colours, a filter, a place
    else if (is_colour(m.what)) p.*m.what = bits(given.value.color);
    else if (m.plain == unknown) p.*m.what = given.value.num;
    else if (given.value.num != m.plain) p.*m.what = unknown;
  }
  if (given.prop == LV_STYLE_RECOLOR_OPA) put_recolor(p, given.value.num);
}

consteval void put(paint& p, const lv_style_t* style) {
  for (auto at = static_cast<const lv_style_const_prop_t*>(style->values_and_props); at->prop != LV_STYLE_PROP_INV; ++at) put_one(p, *at);
}

template <class A>
consteval int value_of(const A& a) {
  if constexpr (requires { lower(a.v.v0).red; }) return bits(lower(a.v.v0));
  else if constexpr (requires { static_cast<int>(lower(a.v.v0)); }) return static_cast<int>(lower(a.v.v0));
  else return unknown;
}

// A member of crui::style that says something here; `plain` is as in prop_meaning.
struct member_meaning {
  std::meta::info member;
  said what;
  int plain = unknown;
};
template <class S>
inline constexpr member_meaning member_meanings[] = {
    {^^S::text_color, &paint::text},     {^^S::text_opa, &paint::text_opa},           {^^S::bg_color, &paint::ground},
    {^^S::bg_grad_color, &paint::far},   {^^S::bg_opa, &paint::opa},                  {^^S::bg_grad_dir, &paint::grad},
    {^^S::bg_grad, &paint::grad},        {^^S::bg_main_opa, &paint::grad, solid},     {^^S::bg_grad_opa, &paint::grad, solid},
    {^^S::bg_image_src, &paint::image},  {^^S::opa, &paint::fade},                    {^^S::opa_layered, &paint::fade, solid},
    {^^S::color_filter_dsc, &paint::shade}, {^^S::blend_mode, &paint::shade, LV_BLEND_MODE_NORMAL}, {^^S::layout, &paint::layout},
};

consteval void put_value(int& to, int value, int plain) {
  if (plain == unknown || value == unknown) to = value;
  else if (value != plain) to = unknown;
}

// The number that a member stands for, `unknown` where it follows a state.
template <class A>
consteval int number_of(const A& a) {
  return a.follows == follows_nothing ? value_of(a) : unknown;
}

template <class S>
consteval bool places(const S& s) {
  return s.align.set || s.x.set || s.y.set || s.translate_x.set || s.translate_y.set;
}

// Only the members that are set make a call: a style has many, and most are not.
template <class S>
consteval void put_style(paint& p, const S& s, bool with_place) {
  template for (constexpr member_meaning m : member_meanings<S>)
    if (s.[:m.member:].set) put_value(p.*m.what, number_of(s.[:m.member:]), m.plain);
  if (with_place && places(s)) p.moved = unknown;
  if (s.recolor_opa.set) put_recolor(p, number_of(s.recolor_opa));
}

// The members of paint that a style sets.
template <class P>
inline constexpr std::meta::info paint_members[] = {^^P::text, ^^P::text_opa, ^^P::ground, ^^P::far, ^^P::opa, ^^P::grad,
                                                    ^^P::image, ^^P::fade, ^^P::shade, ^^P::layout, ^^P::moved};

template <class P>
consteval void lay_over(P& p, const P& over) {
  // A ground of its own in a state takes the place of the one that the code states for the rest.
  if (over.stated || over.draws()) p.stated = over.stated;
  if (over.stated) p.far = p.grad = p.image = unset;
  template for (constexpr auto m : paint_members<P>)
    if (over.[:m:] != unset) p.[:m:] = over.[:m:];
  p.skip = p.skip || over.skip;
}

// What the code states: the layer that crui::text_ground or crui::contrast_unchecked made.
consteval paint statement_of(const style_layer& l) {
  paint over;
  over.skip = l.selector == contrast_unchecked_selector;
  if (!over.skip) {
    over.stated = true;
    put(over, l.style);
  }
  return over;
}

// ---- states ----------------------------------------------------------------------------------

inline constexpr unsigned state_bits = 0xffff;
inline constexpr unsigned part_bits = 0xff0000;

struct state_word {
  unsigned bit;
  const char* text;
};
// Every state but the disabled one, which WCAG 1.4.3 exempts.
inline constexpr state_word state_words[] = {
    {LV_STATE_ALT, "in the state alt"}, {LV_STATE_CHECKED, "checked"},     {LV_STATE_FOCUSED, "focused"},
    {LV_STATE_FOCUS_KEY, "focused with a key"}, {LV_STATE_EDITED, "edited"}, {LV_STATE_HOVERED, "hovered"},
    {LV_STATE_PRESSED, "pressed"},      {LV_STATE_SCROLLED, "scrolled"},   {LV_STATE_USER_1, "in the state user_1"},
    {LV_STATE_USER_2, "in the state user_2"}, {LV_STATE_USER_3, "in the state user_3"}, {LV_STATE_USER_4, "in the state user_4"},
};

// What the styles of one part of a widget of some kind say for a state.
struct state_paint {
  unsigned state;
  paint says;
};

// What the look of a theme gives a part of every widget of a kind: at rest, and in each state that it names.
struct kind_look {
  paint rest;
  const state_paint* first = nullptr;
  std::size_t count = 0;

  consteval bool says_nothing() const { return count == 0 && rest.empty(); }
};

// The styles of one part of a widget by state, in the order in which LVGL ranks them: a later one wins. Each
// state is an object of its own: most widgets have none, and pay for none.
struct cascade {
  static constexpr std::size_t most = 7;
  paint rest;
  state_paint* in[most]{};
  std::size_t count = 0;
  bool is_full = false;
  unsigned skipped = 0;  // states that only a theme names and the widget is never in

  cascade() = default;
  cascade(const cascade&) = delete;
  cascade& operator=(const cascade&) = delete;
  constexpr ~cascade() {
    for (std::size_t i = 0; i < count; ++i) delete in[i];
  }

  consteval void begin_with(const kind_look& look) {
    rest = look.rest;
    for (; count < look.count; ++count) in[count] = new state_paint(look.first[count]);
  }

  consteval void add(lv_style_selector_t selector, const paint& p) {
    if ((selector & static_cast<unsigned>(LV_STATE_DISABLED)) != 0 || p.empty()) return;
    const unsigned s = selector & state_bits;
    skipped &= ~s;
    if (s == 0) return lay_over(rest, p);
    std::size_t i = 0;
    while (i < count && in[i]->state < s) ++i;
    if (i < count && in[i]->state == s) return lay_over(in[i]->says, p);
    insert(i, s, p);
  }
  consteval void insert(std::size_t at, unsigned s, const paint& p) {
    is_full = is_full || count == most;
    if (is_full) return;
    for (std::size_t k = count++; k > at; --k) in[k] = in[k - 1];
    in[at] = new state_paint{s, p};
  }

  // What the widget looks like in the states `on`.
  consteval paint now(unsigned on) const {
    paint p = rest;
    for (std::size_t i = 0; i < count; ++i)
      if ((in[i]->state & ~on) == 0) lay_over(p, in[i]->says);
    return p;
  }
  consteval unsigned known() const {
    unsigned all = 0;
    for (std::size_t i = 0; i < count; ++i) all |= in[i]->state;
    return all & ~skipped;
  }
};

// ---- themes ----------------------------------------------------------------------------------

// Adds what a theme gives a part of the widgets of a class.
consteval void add_theme(cascade& out, const theme_styles& theme, unsigned part, std::meta::info widgets) {
  const theme_entry* const entries = theme_access::first(theme);
  for (std::size_t i = 0; i < theme_access::count(theme); ++i) {
    if ((entries[i].selector & part_bits) != part || std::meta::reflect_constant(entries[i].widget) != widgets) continue;
    paint p;
    put(p, entries[i].style);
    out.add(entries[i].selector, p);
  }
}

// What LVGL's look, and theme L over it, give part `Part` of the widgets of a kind.
template <fixed W, unsigned Part, class L>
consteval kind_look read_look() {
  cascade out;
  if constexpr (lvgl_has_a_theme<typename L::display>)
    for (const lvgl_look_row& r : lvgl_look_rows)
      if (r.part == Part && W.sv() == r.kind) out.add(r.state, {.text = r.text, .ground = r.ground, .opa = r.opa, .shade = r.shade});
  // A program with a theme has read crui/theme.hpp, which knows the class of each kind of widget.
  if constexpr (L::count != 0) add_theme(out, L::theme, Part, widget_classes<typename L::later>::of(W.sv()));
  std::vector<typename when_used<L, state_paint>::type> states;
  for (std::size_t i = 0; i < out.count; ++i) states.push_back(*out.in[i]);
  return {out.rest, std::define_static_array(states).data(), out.count};
}
template <fixed W, unsigned Part, class L>
inline constexpr kind_look look_of_kind = read_look<W, Part, L>();

// The looks of the program: LVGL's own, or one for each theme that it declares.
template <class List>
struct looks_of;
template <>
struct looks_of<theme_list<>> {
  static constexpr std::size_t count = 1;
  template <std::size_t>
  using at = lvgl_alone;
};
template <const theme_styles&... T>
  requires(sizeof...(T) != 0)
struct looks_of<theme_list<T...>> {
  static constexpr std::size_t count = sizeof...(T);
  template <std::size_t I>
  using at = with_theme<T...[I]>;
};

// What look number `mode` gives, or the last one: a mode look has a design for each mode, also where the display has
// one theme for all. The walk takes the number and not the theme, so that it is made once for all themes.
template <fixed W, unsigned Part, class Looks>
consteval const kind_look& look_in(std::size_t mode) {
  const kind_look* out = nullptr;
  template for (constexpr auto i : indices<Looks::count>)
    if (i <= mode) out = &look_of_kind<W, Part, typename Looks::template at<i>>;
  return *out;
}

// ---- the scene: what lies under a node, and what it inherits ----------------------------------

consteval int mix(int top, int under, int opa) {
  if (opa >= solid || top == under) return top;
  if (opa == 0) return under;
  int out = 0;
  for (int shift = 16; shift >= 0; shift -= 8)
    out |= (((top >> shift & 255) * opa + (under >> shift & 255) * (solid - opa)) / solid) << shift;
  return out;
}

struct scene {
  int text = black;
  int text_opa = solid;
  int ground = white;
  int far = white;  // the other end of a ground that is a range of colours
  int fade = solid;
  int shade = 0;  // how much black LVGL mixes into every colour
  unsigned why = sure;  // about the ground
  unsigned why_text = sure;
  bool skip = false;
  bool is_beside = false;   // the ground is that of another widget of the same parent, which may lie here
  unsigned on = 0;          // the states of `who` that this scene is about
  unsigned trickled = 0;    // the states that a widget above hands to those in it (.state_trickle)
  bool is_handed = false;   // whether a widget above does so: a widget in it is checked when that one is
  std::meta::info holds{};  // what .checked of a widget above follows, in a scene where that widget is checked
  std::string_view who{};

  consteval unsigned doubts() const { return why | why_text; }
  // Why a text here is an error, when it is no plain lack of contrast.
  consteval unsigned reason() const { return is_beside && doubts() == sure ? unsigned{beside} : doubts(); }
  consteval int shaded(int colour) const { return mix(black, colour, shade); }
  // Whether the text and the ground are two colours and nothing else, a pair that a screen repeats many times.
  consteval bool is_plain() const { return doubts() == sure && text_opa == solid && fade == solid && shaded(white) == white && ground == far; }
};

consteval void enter_text(scene& s, const paint& p) {
  if (p.text != unset) {
    s.text = p.text;
    s.why_text &= ~bound_text;
  }
  if (p.text_opa != unset) s.text_opa = p.text_opa;
  if (s.text == unknown || s.text_opa == unknown) s.why_text |= bound_text;
}

consteval void enter_effects(scene& s, const paint& p) {
  if (p.shade == unknown) s.why |= tinted;
  else if (p.shade != unset) s.shade = solid - (solid - s.shade) * (solid - p.shade) / solid;
  if (p.fade == unknown) s.why |= faded;
  else if (p.fade != unset) s.fade = s.fade * p.fade / solid;
}

// The far end of a ground, where `from` is the near one: another colour only under a gradient. LVGL draws a gradient
// to black when no style names its far colour.
consteval int far_end(const paint& p, int from) {
  if (p.grad == unset || p.grad == LV_GRAD_DIR_NONE) return from;
  if (p.grad == unknown) return unknown;
  return p.far == unset ? black : p.far;
}

// A ground that covers all that lies under it, or a part of it.
consteval void enter_ground(scene& s, const paint& p) {
  if (p.opa == unknown || p.ground == unknown) {
    s.why |= bound_ground;
    return;
  }
  const int cover = p.opa * s.fade / solid;
  if (cover >= solid) {
    s.why &= tinted | faded;
    s.skip = p.skip;
    s.is_beside = false;
  }
  const int from = p.ground == unset ? white : p.ground;
  const int to = far_end(p, from);
  if (to == unknown) s.why |= gradient;
  s.ground = mix(s.shaded(from), s.ground, cover);
  s.far = mix(s.shaded(to == unknown ? from : to), s.far, cover);
}

// Goes into a widget, or a part of one, whose styles say `p`.
consteval void enter(scene& s, const paint& p) {
  enter_text(s, p);
  enter_effects(s, p);
  s.skip = s.skip || p.skip;
  if (p.stated) {
    s.ground = p.ground;
    s.far = p.far == unset ? s.ground : p.far;
    s.why = sure;
    s.skip = p.skip;
    s.is_beside = false;
    return;
  }
  if (p.opa != unset && p.opa != 0) enter_ground(s, p);
  if (p.image != unset) s.why |= picture;
}

// ---- contrast --------------------------------------------------------------------------------

// The relative luminance of a colour and the contrast of two, as WCAG 2.2 defines them.
consteval double linear(int channel) {
  constexpr double straight_until = 0.04045, slope = 12.92, offset = 0.055, exponent = 2.4;
  const double c = channel / 255.0;
  return c <= straight_until ? c / slope : __builtin_pow((c + offset) / (1 + offset), exponent);
}
consteval double luminance(int c) {
  constexpr double red = 0.2126, green = 0.7152, blue = 0.0722;
  return red * linear(c >> 16 & 255) + green * linear(c >> 8 & 255) + blue * linear(c & 255);
}
consteval double ratio(double a, double b) {
  constexpr double flare = 0.05;
  return a > b ? (a + flare) / (b + flare) : (b + flare) / (a + flare);
}

// The least contrast of a colour on a ground that is anything from `from` to `to`: 1 for a colour as bright as one on
// the way. A colour between two can be darker than both, so the way is looked at in steps.
consteval double least_contrast(int colour, int from, int to) {
  constexpr int step = 15;
  const double t = luminance(colour);
  double low = luminance(from), high = low;
  for (int part = step; from != to && part <= solid; part += step) {
    const double l = luminance(mix(to, from, part));
    if (l < low) low = l;
    if (l > high) high = l;
  }
  if (t >= low && t <= high) return 1;
  return t < low ? ratio(t, low) : ratio(t, high);
}

// ---- what is found ---------------------------------------------------------------------------

struct problem {
  int text, ground, far;
  double got;
  unsigned why;
  unsigned on;
  std::string_view who, what;
  const char* words;
  bool icon;
  std::size_t mode;

  consteval bool is_seen_as(const problem& p) const {
    return text == p.text && ground == p.ground && why == p.why && what == p.what && words == p.words;
  }
};

// Ends a text that is a constant, is empty for one that is not.
inline constexpr char no_words[] = "";

// LVGL's icons and those of crui/icons_font.hpp are one character of the private use area, U+E000 to U+F8FF.
consteval bool is_icon(const char* t) {
  const auto byte = [&](int i) { return static_cast<unsigned char>(t[i]); };
  constexpr unsigned lead_e = 0xee, lead_f = 0xef, past_private = 0xa4;
  if (byte(0) != lead_e && byte(0) != lead_f) return false;
  return (byte(0) == lead_e || byte(1) < past_private) && byte(1) != 0 && byte(2) != 0 && byte(3) == 0;
}

struct findings {
  static constexpr int most = 32;  // more than anyone reads in one error
  static constexpr int remembered = 8;
  problem* bad = nullptr;  // room for `most`, or null to know only whether there is one
  int count = 0;
  // The pairs that were enough: a screen has a few, and most of its texts repeat them.
  int good_text[remembered]{}, good_ground[remembered]{};
  int good = 0;
  std::size_t mode = 0;   // the theme that is walked, and the mode of a mode look
  std::size_t modes = 1;  // how many a mode look has

  // A widget that looks the same in several states has one problem.
  consteval void add(const problem& p) {
    if (bad == nullptr) {
      count = 1;
      return;
    }
    for (int i = 0; i < count; ++i) {
      const problem& q = bad[i];
      if (q.is_seen_as(p)) return;
    }
    if (count < most) bad[count++] = p;
  }
  consteval bool is_good(const scene& s) const {
    for (int i = 0; i < good; ++i)
      if (good_text[i] == s.text && good_ground[i] == s.ground) return s.is_plain();
    return false;
  }
  consteval void remember(const scene& s) {
    if (s.is_plain() && good < remembered) good_text[good] = s.text, good_ground[good++] = s.ground;
  }
};

// The colour that a text is seen in and its least contrast, which is 0 when they are not known.
struct sight {
  int colour;
  double got;
};
consteval sight look_at(const scene& s) {
  if (s.doubts() != sure) return {s.text, 0};
  const int cover = s.text_opa * s.fade / solid;
  const int own = s.shaded(s.text);
  const sight near{mix(own, s.ground, cover), least_contrast(mix(own, s.ground, cover), s.ground, s.far)};
  if (cover == solid || s.ground == s.far) return near;
  const sight other{mix(own, s.far, cover), least_contrast(mix(own, s.far, cover), s.ground, s.far)};
  return other.got < near.got ? other : near;
}

// Compares the text of a scene with its ground. `mark`: what is drawn is an icon of LVGL's.
consteval void judge(findings& f, const scene& s, std::string_view what, const char* words, bool mark = false) {
  if (s.skip || f.is_good(s)) return;
  const sight seen = look_at(s);
  if (seen.got >= enough) return f.remember(s);
  const bool icon = mark || is_icon(words);
  if (seen.got < (icon ? enough_icon : enough))
    f.add({seen.colour, s.ground, s.far, seen.got, s.reason(), s.on, s.who, what, words, icon, f.mode});
}

// ---- the walk -------------------------------------------------------------------------------

inline constexpr const char* writers[] = {"label", "arclabel", "checkbox", "dropdown", "roller", "textarea", "spinbox"};

// Whether the text that a widget of this kind draws itself is judged. docs/contrast.md lists the others that draw text.
consteval bool draws_text(std::string_view kind) {
  for (const char* w : writers)
    if (w == kind) return true;
  return false;
}

// Whether text is judged in N or below it: a subtree without any is not walked. Rows and pages always are.
template <class N>
inline constexpr bool holds_text = requires(const N& n) { n.kids; } || requires(const N& n) { n.arms; };
template <fixed W, class... K>
inline constexpr bool node_holds_text = draws_text(W.sv()) || (false || ... || holds_text<K>);

// A property of a widget that holds a style, and what the style is for.
struct style_slot {
  std::meta::info member;
  lv_style_selector_t selector;
};
template <class P>
inline constexpr style_slot style_slots[] = {
    {^^P::style, LV_PART_MAIN},           {^^P::style_alt, LV_STATE_ALT},
    {^^P::style_checked, LV_STATE_CHECKED}, {^^P::style_edited, LV_STATE_EDITED},
    {^^P::style_focus_key, LV_STATE_FOCUS_KEY}, {^^P::style_focused, LV_STATE_FOCUSED},
    {^^P::style_hovered, LV_STATE_HOVERED}, {^^P::style_pressed, LV_STATE_PRESSED},
    {^^P::style_scrolled, LV_STATE_SCROLLED}, {^^P::style_cursor, LV_PART_CURSOR},
    {^^P::style_indicator, LV_PART_INDICATOR}, {^^P::style_selected, LV_PART_SELECTED},
};

template <unsigned Part>
struct part_styles {
  cascade& all;
  bool with_place;  // whether it is asked for where the styles place the widget too

  template <class Style>
  consteval void slot(const Style& style, lv_style_selector_t selector) const {
    paint p;
    put_style(p, style, with_place);
    all.add(selector, p);
  }
  consteval void constant(const lv_style_t* style, lv_style_selector_t selector) const {
    if ((selector & part_bits) != Part) return;
    paint p;
    put(p, style);
    all.add(selector, p);
  }
  // A ground may be stated for one state (crui::on("alt", crui::text_ground(...))); the rest holds in every state.
  consteval void state(const style_layer& l) const {
    const unsigned in = l.selector & state_bits;
    if (in == 0) return lay_over(all.rest, statement_of(l));
    all.add(in, statement_of(l));
  }
  consteval void layers(style_layers list) const {
    for (const style_layer& l : list.list()) {
      if (!is_statement(l.selector)) constant(l.style, l.selector);
      else if (Part == LV_PART_MAIN && states_contrast(l.selector)) state(l);
    }
  }
  // What the properties of a widget give it.
  template <class P>
  consteval void own(const P& p) const {
    template for (constexpr style_slot slot : style_slots<P>)
      if ((slot.selector & part_bits) == Part && p.[:slot.member:].has) this->slot(p.[:slot.member:].value, slot.selector);
    if (p.style.has && p.style.value.layers.count != 0) layers(p.style.value.layers);
  }
  // The styles of a mode look in mode `mode`.
  consteval void look(const mode_object& m, std::size_t mode) const {
    for (std::size_t k = 0; k < m.per; ++k) constant(m.at(mode, k).style, m.at(mode, k).selector);
  }
};

template <class N>
consteval bool is_checked_by_itself(const N& n) {
  return n.p.checked.set || n.p.checkable.set;
}

// The styles of part `Part` of a node in the order in which LVGL gets them: the theme's, then what the node says.
template <unsigned Part, class L, class N>
consteval void add_styles(cascade& all, findings& f, const N& n, bool can_be_checked, bool with_place = false) {
  if (const kind_look& look = look_in<N::kind, Part, L>(f.mode); n.how != start::group && !look.says_nothing()) all.begin_with(look);
  if (!can_be_checked && !is_checked_by_itself(n)) all.skipped = LV_STATE_CHECKED;
  const part_styles<Part> add{all, with_place};
  if (n.p.look.set) {
    const mode_object& m = *n.p.look.v.v0.object;
    if (m.modes > f.modes) f.modes = m.modes;
    add.look(m, f.mode);
  }
  add.own(n.p);
}

template <class N>
consteval const char* words_of(const N& n) {
  if constexpr (requires { static_cast<const char*>(n.p.text.v.v0); }) {
    if (n.p.text.set && n.p.text.follows == follows_nothing) return n.p.text.v.v0;
  }
  return no_words;
}

// A part of a widget that draws text of its own on the widget, in the states that the widget is in.
template <unsigned Part, class L, class N>
consteval void judge_part(findings& f, const N& n, scene s, unsigned on, std::string_view what, bool mark = false) {
  cascade all;
  add_styles<Part, L>(all, f, n, true);
  paint p = all.now(on);
  if (Part == LV_PART_CURSOR && (p.opa == unset || p.opa == 0)) return;  // LVGL draws the character again only on a ground
  if (mark) p.image = unset;  // the mark is the picture
  const bool unchecked = s.skip;
  enter(s, p);
  s.skip = s.skip || unchecked;  // crui::contrast_unchecked holds for the parts of the widget too
  judge(f, s, what, no_words, mark);
}

// The list that a dropdown opens is a widget of its own on the screen, styled by the theme alone.
template <class L>
consteval void judge_open_list(findings& f) {
  scene list;
  enter(list, look_in<"screen", LV_PART_MAIN, L>(f.mode).rest);
  enter(list, look_in<"dropdownlist", LV_PART_MAIN, L>(f.mode).rest);
  judge(f, list, "list that a dropdown opens", no_words);
  constexpr unsigned checked = LV_STATE_CHECKED, pressed = LV_STATE_PRESSED;
  cascade rows;
  rows.begin_with(look_in<"dropdownlist", LV_PART_SELECTED, L>(f.mode));
  for (const unsigned on : {checked, pressed, checked | pressed}) {
    scene s = list;
    s.on = on;
    s.who = "row";
    enter(s, rows.now(on));
    judge(f, s, "row of the list that a dropdown opens", no_words);
  }
}

// The texts that parts of a widget draw. `on` are the states the widget is in.
template <class L, class N>
consteval void judge_parts(findings& f, const N& n, const scene& s, unsigned on) {
  constexpr std::string_view kind = N::kind.sv();
  if constexpr (kind == "roller") {
    judge_part<LV_PART_SELECTED, L>(f, n, s, on, "selected row of the roller (its part selected)");
  } else if constexpr (kind == "spinbox" || kind == "textarea") {
    judge_part<LV_PART_CURSOR, L>(f, n, s, on, "character under the cursor");
  } else if constexpr (kind == "checkbox") {
    judge_part<LV_PART_INDICATOR, L>(f, n, s, on | LV_STATE_CHECKED, "mark of the checkbox", true);
  } else if constexpr (kind == "dropdown") {
    judge_part<LV_PART_INDICATOR, L>(f, n, s, on, "arrow of the dropdown", true);
    if (on == 0) judge_open_list<L>(f);
  }
}

// Every text that a widget draws itself.
template <class L, class N>
consteval void judge_texts(findings& f, const N& n, scene s, unsigned on) {
  if constexpr (requires { n.p.recolor; }) {
    if (n.p.recolor.set) s.why_text |= marked_text;
  }
  judge(f, s, N::kind.sv(), words_of(n));
  judge_parts<L>(f, n, s, on);
  if constexpr (requires { n.p.placeholder_text; }) {
    if (n.p.placeholder_text.set) judge_part<LV_PART_TEXTAREA_PLACEHOLDER, L>(f, n, s, on, "placeholder of the textarea (its part custom_first)");
  }
}

template <class N>
inline constexpr auto& kids_in = kid_members<std::remove_cvref_t<decltype(N::kids)>>;

// The rectangle of a child in its parent, as far as its properties say it: a side that they do not say is far away.
struct place {
  static constexpr int away = 1 << 29;  // LVGL's coordinates are below it, and its percentages from it on
  int left = -away, top = -away, right = away, bottom = away;

  consteval bool is_apart_from(const place& o) const { return right <= o.left || o.right <= left || bottom <= o.top || o.bottom <= top; }
};

// A number of pixels that a property says; `otherwise` when it is not set, `place::away` when it says no such number.
template <class A, class V>
consteval int pixels(const A& a, const V& value, int otherwise) {
  if (!a.set) return otherwise;
  const int n = a.follows == follows_nothing ? static_cast<int>(lower(value)) : place::away;
  return n > -place::away && n < place::away ? n : place::away;
}

// The two ends of a child in one direction, where its start and its size are known.
consteval void put_ends(int& from, int& to, int start, int size) {
  if (start == place::away) return;
  from = start;
  if (size != place::away) to = start + size;
}

// Whether `.x` counts from the left side of the parent, and `.y` from its top.
consteval bool is_from_left(lv_align_t a) {
  return a == LV_ALIGN_DEFAULT || a == LV_ALIGN_TOP_LEFT || a == LV_ALIGN_LEFT_MID || a == LV_ALIGN_BOTTOM_LEFT;
}
consteval bool is_from_top(lv_align_t a) {
  return a == LV_ALIGN_DEFAULT || a == LV_ALIGN_TOP_LEFT || a == LV_ALIGN_TOP_MID || a == LV_ALIGN_TOP_RIGHT;
}

template <class N>
consteval place place_of(const N& n, const paint& p) {
  place out;
  if (n.p.align.follows != follows_nothing || n.p.overflow_visible.set || p.moved != unset) return out;
  const auto align = n.p.align.set ? static_cast<lv_align_t>(n.p.align.v.v0) : LV_ALIGN_DEFAULT;
  if (is_from_left(align))
    put_ends(out.left, out.right, pixels(n.p.pos, n.p.pos.v.v0, pixels(n.p.x, n.p.x.v.v0, 0)),
             pixels(n.p.size, n.p.size.v.v0, pixels(n.p.width, n.p.width.v.v0, place::away)));
  if (is_from_top(align))
    put_ends(out.top, out.bottom, pixels(n.p.pos, n.p.pos.v.v1, pixels(n.p.y, n.p.y.v.v0, 0)),
             pixels(n.p.size, n.p.size.v.v1, pixels(n.p.height, n.p.height.v.v0, place::away)));
  return out;
}

// What a child leaves on the screen where a later one may lie: colours, or what cannot be said of it.
struct remains {
  static constexpr int most = 6;
  unsigned why = sure;
  int colours[most]{};
  int count = 0;

  consteval void add(int colour) {
    for (int i = 0; i < count; ++i)
      if (colours[i] == colour) return;
    if (count == most) why |= beside;
    else colours[count++] = colour;
  }
  consteval void add(const paint& p) {
    if (p.image != unset) why |= picture;
    if (p.opa == unset || p.opa == 0) return;
    scene alone;
    enter(alone, p);
    if (is_one_colour(p, alone)) add(alone.ground);
    else why |= beside;
  }
  // Whether nothing that lies under a widget is seen through it, and its ground is one colour.
  static consteval bool is_one_colour(const paint& p, const scene& alone) {
    return p.opa == solid && alone.fade == solid && alone.why == sure && alone.ground == alone.far;
  }
};

consteval bool is_picture(std::string_view kind) { return kind == "image" || kind == "canvas" || kind == "animimg"; }

template <class L, class K>
consteval void add_remains(remains& r, findings& f, const K& k);

// What an arm of crui::shown may leave: its tree, or a page of another file.
template <class L, class A>
consteval void add_arm(remains& r, findings& f, const A& arm) {
  using shows = std::remove_cv_t<std::remove_pointer_t<decltype(arm.tree)>>;  // void for an arm that shows nothing
  if constexpr (requires { arm.tree->kids; }) add_remains<L>(r, f, *arm.tree);
  else if (!std::is_void_v<shows>) r.why |= beside;
}

// Adds what a widget and those in it leave. An arc, a line and a text without a ground leave nothing.
template <class L, class K>
consteval void add_remains(remains& r, findings& f, const K& k) {
  if constexpr (is_node<K>) {
    if (is_picture(K::kind.sv())) r.why |= picture;
    cascade all;
    add_styles<LV_PART_MAIN, L>(all, f, k, false);
    r.add(all.rest);
    for (std::size_t i = 0; i < all.count; ++i) r.add(all.now(all.in[i]->state));
  }
  if constexpr (requires { k.kids; }) {
    template for (constexpr auto m : kids_in<K>) add_remains<L>(r, f, k.kids.[:m:]);
  } else if constexpr (requires { k.arms; }) {
    template for (constexpr auto m : kid_members<std::remove_cvref_t<decltype(k.arms)>>) add_arm<L>(r, f, k.arms.[:m:]);
  } else {
    r.why |= picture;  // crui::painted, crui::collage
  }
}

// Whether a child is placed by itself and not by the layout of its parent.
template <class K>
consteval bool lies_free(const K& k) {
  if constexpr (is_node<K>) return k.p.ignore_layout.set || k.p.floating.set;
  else return !requires { k.kids; };
}

template <class L, class N>
consteval void walk(findings& f, const N& n, const scene& under, bool can_be_checked = false);
template <class L, class N>
consteval void walk_states(findings& f, const N& n, const cascade& all, const scene& under, bool can_be_checked);

// Walks a child on the ground of its parent, and on each that a child before it leaves where it may lie: its text must
// be readable on all of them.
template <class L, class K>
consteval void walk_over(findings& f, const K& k, scene s, const remains& under) {
  s.why |= under.why;
  walk<L>(f, k, s);
  s.is_beside = true;
  for (int i = 0; i < under.count; ++i) {
    if (under.colours[i] == s.ground && s.ground == s.far) continue;
    scene other = s;
    other.ground = other.far = under.colours[i];
    walk<L>(f, k, other);
  }
}

consteval bool hides_all(const paint& p) { return p.opa == solid && (p.fade == unset || p.fade == solid); }
// Whether a widget has a ground of its own in every state that hides what lies under it.
consteval bool hides_all(const cascade& all) {
  if (!hides_all(all.rest)) return false;
  for (std::size_t i = 0; i < all.count; ++i)
    if (!hides_all(all.now(all.in[i]->state))) return false;
  return true;
}

// Where a child lies. One that a layout places may be anywhere, but on no other that it places.
struct spot {
  bool free;
  place where;

  consteval bool may_meet(const spot& o) const { return (free || o.free) && !where.is_apart_from(o.where); }
};
template <class L, class K>
consteval spot spot_of(findings& f, const K& k, bool laid_out) {
  spot out{.free = !laid_out || lies_free(k), .where = {}};
  if constexpr (is_node<K>) {
    if (out.free) {
      cascade all;
      add_styles<LV_PART_MAIN, L>(all, f, k, false, true);
      out.where = place_of(k, all.rest);
    }
  }
  return out;
}

// What the children of `n` before number `own` leave where that one may lie.
template <class L, class N>
consteval remains left_under(findings& f, const N& n, std::size_t own, const spot& at, bool laid_out) {
  remains all;
  std::size_t i = 0;
  template for (constexpr auto m : kids_in<N>)
    if (i++ < own && at.may_meet(spot_of<L>(f, n.kids.[:m:], laid_out))) add_remains<L>(all, f, n.kids.[:m:]);
  return all;
}

// Walks child number `own` of a widget of which some are placed by hand.
template <class L, class N, class K>
consteval void walk_free_kid(findings& f, const N& n, const K& k, std::size_t own, const scene& s, bool laid_out) {
  if constexpr (is_node<K>) {
    cascade all;
    add_styles<LV_PART_MAIN, L>(all, f, k, false);
    if (own == 0 || hides_all(all)) return walk_states<L>(f, k, all, s, false);
  }
  walk_over<L>(f, k, s, left_under<L>(f, n, own, spot_of<L>(f, k, laid_out), laid_out));
}

template <class L, class N>
consteval void walk_free_kids(findings& f, const N& n, const scene& s, bool laid_out) {
  std::size_t own = 0;
  template for (constexpr auto m : kids_in<N>) {
    if constexpr (holds_text<std::remove_cvref_t<decltype(n.kids.[:m:])>>) walk_free_kid<L>(f, n, n.kids.[:m:], own, s, laid_out);
    ++own;
  }
}

template <class N>
consteval bool any_lies_free(const N& n) {
  bool any = false;
  template for (constexpr auto m : kids_in<N>) any = any || lies_free(n.kids.[:m:]);
  return any;
}

template <class L, class N>
consteval void walk_kids(findings& f, const N& n, const scene& s, bool laid_out) {
  if constexpr (kids_in<N>.size() > 1) {
    if (!laid_out || any_lies_free(n)) return walk_free_kids<L>(f, n, s, laid_out);
  }
  template for (constexpr auto m : kids_in<N>)
    if constexpr (holds_text<std::remove_cvref_t<decltype(n.kids.[:m:])>>) walk<L>(f, n.kids.[:m:], s);
}

// Whether a text looks the same in two scenes.
consteval bool same_sight(const scene& a, const scene& b) {
  return a.ground == b.ground && a.far == b.far && a.text == b.text && a.text_opa == b.text_opa && a.fade == b.fade && a.shaded(white) == b.shaded(white);
}

// A page of another file is checked in its own file, on the ground of the screen: that is what it must be shown on.
template <class L>
consteval void check_page_ground(findings& f, const scene& s) {
  scene screen;
  enter(screen, look_in<"screen", LV_PART_MAIN, L>(f.mode).rest);
  const bool same = s.doubts() == sure && same_sight(s, screen);
  if (!same && !s.skip) f.add({s.text, s.ground, screen.ground, 0, other_ground, s.on, s.who, "page", no_words, false, f.mode});
}

template <class L, class N>
consteval void walk_arms(findings& f, const N& n, const scene& s) {
  template for (constexpr auto m : kid_members<std::remove_cvref_t<decltype(n.arms)>>) {
    const auto& arm = n.arms.[:m:];
    using shows = std::remove_cv_t<std::remove_pointer_t<decltype(arm.tree)>>;  // void for an arm that shows nothing
    if constexpr (requires { arm.tree->kids; }) walk<L>(f, *arm.tree, s);
    else if constexpr (!std::is_void_v<shows>) check_page_ground<L>(f, s);
  }
}

// The rows of a list, one template for each: the row that .selected names is checked, and the template does not say so.
template <class L, class N>
consteval void walk_rows(findings& f, const N& n, const scene& s) {
  bool selects = false;
  if constexpr (requires { n.options.selected.state.source; }) selects = !is_null(n.options.selected.state.source);
  template for (constexpr auto m : kids_in<N>) walk<L>(f, n.kids.[:m:], s, selects);
}

// What the state of a widget follows, where it follows one.
template <class A>
consteval std::meta::info followed_by(const A& a) {
  return a.set && a.follows != follows_nothing ? std::meta::reflect_constant(a.bound) : std::meta::info{};
}

// Whether the node says that LVGL lays its children out. An LVGL without flex has no .flex_flow.
template <class N>
consteval bool lays_out(const N& n) {
  if constexpr (requires { n.p.flex_flow; }) {
    if (n.p.flex_flow.set) return true;
  }
  return n.how >= start::row;
}

// The widgets that draw a part of theirs, which grows with their value, under what they hold.
consteval bool has_an_indicator(std::string_view kind) { return kind == "slider" || kind == "bar" || kind == "switch"; }

// Turns scene `s` to the states `on` of a widget.
template <class N>
consteval void turn_to(scene& s, const N& n, unsigned on) {
  if (on != s.trickled) {
    s.on = on;
    s.who = N::kind.sv();
    if ((on & static_cast<unsigned>(LV_STATE_CHECKED)) != 0) s.holds = followed_by(n.p.checked);
  }
  if (n.p.state_trickle.set) s.trickled = on, s.is_handed = true;
}

// The widget in the states `on`.
template <class L, class N>
consteval void walk_state(findings& f, const N& n, const cascade& all, scene s, unsigned on) {
  turn_to(s, n, on);
  const paint now = all.now(on);
  enter(s, now);
  if (has_an_indicator(N::kind.sv()) && !now.stated) s.why |= moving;
  if constexpr (draws_text(N::kind.sv())) judge_texts<L>(f, n, s, on);
  if constexpr (kids_in<N>.size() != 0) walk_kids<L>(f, n, s, all.rest.layout > 0 || lays_out(n));
}

// The states to go through. A text that is not checked is walked at rest when there are too many of them.
consteval unsigned named_states(const cascade& all, bool unchecked) {
  if (!all.is_full) return all.known();
  if (!unchecked)
    fail("crui: the compiler checks whether a text can be read in at most seven states of a widget, and its styles name more. "
         "Name fewer states, or say why it need not be checked: crui::contrast_unchecked<\"...\">.");
  return 0;
}

// The states that a widget has only with the one above it that hands them down.
template <class N>
consteval unsigned handed_to(const N& n, const scene& under, bool can_be_checked) {
  const bool is_checked_with_it = under.is_handed && !can_be_checked && !is_checked_by_itself(n);
  return is_checked_with_it ? under.trickled | LV_STATE_CHECKED : under.trickled;
}

// A widget whose styles are `all`, in every set of the states that they name: none, each, and each with others.
template <class L, class N>
consteval void walk_states(findings& f, const N& n, const cascade& all, const scene& under, bool can_be_checked) {
  // Hidden by the very state that this scene is about: nothing of it is seen here.
  if (under.holds != std::meta::info{} && followed_by(n.p.hidden) == under.holds) return;
  const unsigned handed = handed_to(n, under, can_be_checked);
  const unsigned more = named_states(all, under.skip || all.rest.skip) & ~handed;
  unsigned extra = 0;
  do {
    walk_state<L>(f, n, all, under, under.trickled | extra);
    extra = (extra - more) & more;
  } while (extra != 0);
}

template <class L, class N>
consteval void walk(findings& f, const N& n, const scene& under, bool can_be_checked) {
  if constexpr (requires { n.arms; }) {
    walk_arms<L>(f, n, under);
  } else if constexpr (!is_node<N>) {
    walk_rows<L>(f, n, under);
  } else {
    cascade all;
    add_styles<LV_PART_MAIN, L>(all, f, n, can_be_checked);
    walk_states<L>(f, n, all, under, can_be_checked);
  }
}

template <class L, class N>
consteval void walk_on_a_screen(findings& f, const N& n, std::size_t mode) {
  f.mode = mode;
  f.good = 0;
  scene s;
  enter(s, look_in<"screen", LV_PART_MAIN, L>(f.mode).rest);
  walk<L>(f, n, s);
}

template <class Looks, class N>
consteval void find(findings& f, const N& n) {
  f.modes = Looks::count;  // a mode look in the tree may say more
  for (std::size_t mode = 0; mode < f.modes; ++mode) walk_on_a_screen<Looks>(f, n, mode);
}

template <class Looks, class N>
consteval bool is_readable(const N& n) {
  findings f;
  find<Looks>(f, n);
  return f.count == 0;
}

// ---- the message ------------------------------------------------------------------------------

// Templates, so that only a tree with a problem pays for its text.

consteval std::string hex(std::integral auto c) {
  std::string s = "#";
  for (int shift = 20; shift >= 0; shift -= 4) s += "0123456789abcdef"[(c >> shift) & 15];
  return s;
}

consteval std::string tenths(std::floating_point auto v) {
  const auto n = static_cast<std::size_t>(v * 10);
  return decimal(n / 10) + "." + decimal(n % 10);
}

inline constexpr state_word reasons[] = {
    {bound_text, "its text colour follows a state"},
    {marked_text, "the text names colours of its own (.recolor)"},
    {bound_ground, "the colour under it follows a state"},
    {picture, "a picture may lie under it"},
    {gradient, "a gradient of several colours lies under it"},
    {beside, "another widget of the same parent may lie under it"},
    {moving, "the indicator of a slider, a bar or a switch moves under it"},
    {faded, "a layer or a state fades it (.opa_layered, .opa)"},
    {tinted, "LVGL changes its colours when it is drawn (.recolor_opa, .color_filter_dsc, .blend_mode)"},
};

consteval std::string reason(std::integral auto why) {
  for (const state_word& r : reasons)
    if ((why & r.bit) != 0) return r.text;
  return "";
}

consteval std::string states(std::integral auto on) {
  std::string out;
  for (const state_word& s : state_words)
    if ((on & s.bit) != 0) out += std::string(out.empty() ? "" : " and ") + s.text;
  return out;
}

template <class Looks>
consteval std::string in_theme(std::size_t mode) {
  std::string out;
  if constexpr (Looks::count > 1) {
    template for (constexpr auto i : indices<Looks::count>) {
      if (i != mode) continue;
      const std::string_view look = std::meta::display_string_of(std::meta::dealias(^^typename Looks::template at<i>));  // with_theme<name>
      const std::size_t from = look.find('<') + 1;
      out = " in the theme " + str(look.substr(from, look.rfind('>') - from));
    }
  }
  return out;
}

consteval std::string named(const auto& p) {
  const std::string what = "the " + str(p.what);
  if (p.icon && *p.words != 0) return what + " that shows an icon";
  return *p.words == 0 ? what : what + " '" + p.words + "'";
}

consteval std::string undecided_text(const auto& p, const std::string& when) {
  const std::string start = "crui: the compiler cannot tell whether " + named(p) + " can be read" + when + ": " + reason(p.why);
  if ((p.why & (bound_text | marked_text)) != 0)
    return start + ". Give the text a constant colour, or a look that follows the mode (crui::mode_look). If it must stay so, say why: "
                   ".style = ... | crui::contrast_unchecked<\"red and green are both light\">.";
  return start + ". Say what the text lies on: .style = ... | crui::text_ground(tok.color.scrim), or its darkest and lightest colour: "
         "crui::text_ground(tok.color.night, tok.color.dusk). If nothing can be said, say why: "
         "crui::contrast_unchecked<\"the user picks the photo\">.";
}

consteval std::string page_text(const auto& p, const std::string& when) {
  return "crui: a page of another file is checked in its own file, on the ground and with the text colour of the screen (" + hex(p.far) +
         "), and this crui::shown stands on something else" + when +
         ". Leave the ground, the text colour and the opacity of the widgets around it as they are, and give each page its own. If each "
         "page draws its own ground, say so: .style = ... | crui::contrast_unchecked<\"each page draws its ground\">.";
}

consteval std::string unreadable_text(const auto& p, const std::string& when) {
  const std::string ground = p.ground == p.far ? hex(p.ground) : hex(p.ground) + " to " + hex(p.far);
  return "crui: " + named(p) + " cannot be read" + when + ": " + hex(p.text) + " on " + ground + " is a contrast of " + tenths(p.got) +
         ", and " + (p.icon ? "an icon needs 3" : "text needs 4.5") + " (WCAG 2.2). Give the " + str(p.on == 0 ? p.what : p.who) +
         " another text_color or bg_color" + (p.on == 0 ? std::string{} : " for the state " + states(p.on)) + ".";
}

template <class Looks>
consteval std::string message(const auto& p) {
  const std::string when = (p.on == 0 ? std::string{} : " while the " + str(p.who) + " is " + states(p.on)) + in_theme<Looks>(p.mode);
  if (p.why == other_ground) return page_text(p, when);
  return p.why != sure ? undecided_text(p, when) : unreadable_text(p, when);
}

template <class Looks, class N>
consteval std::string messages(const N& n) {
  problem bad[findings::most]{};
  findings f{.bad = bad};
  find<Looks>(f, n);
  std::string all;
  for (int i = 0; i < f.count; ++i) all += (i == 0 ? "" : "\n") + message<Looks>(bad[i]);
  return all;
}

template <const auto& Tree, class Program>
inline constexpr bool is_judged = !project<Program>.rules.unreadable_text && holds_text<std::remove_cvref_t<decltype(Tree)>>;

template <class Program>
using program_themes = std::remove_cvref_t<decltype(display_themes<Program>)>;

// A variable, so that the compiler walks the tree once: a call with constant arguments in a template is worked out twice.
template <class Looks, const auto& Tree>
inline constexpr bool readable = is_readable<Looks>(Tree);

// Every text of the tree that cannot be read, one message a line; empty when there is none.
template <const auto& Tree, class Program>
consteval std::string_view problems() {
  if constexpr (is_judged<Tree, Program>) {
    using looks = looks_of<program_themes<Program>>;
    // Only a tree with a problem pays for the room to describe it.
    if constexpr (!readable<looks, Tree>) return std::define_static_string(messages<looks>(Tree));
  }
  return {};
}

// Worked out once for a tree, wherever it is mounted.
template <const auto& Tree, class Program = override>
inline constexpr std::string_view unreadable = problems<Tree, Program>();

// Whether the display of `parent` holds a look that the text of the tree was checked with.
template <const auto& Tree, class Program = override>
bool was_checked_with_the_look_of(const lv_obj_t* parent) {
  if constexpr (is_judged<Tree, Program>) return declared_themes<program_themes<Program>>::shown_by(parent);
  else return true;
}

}  // namespace crui::detail::contrast
