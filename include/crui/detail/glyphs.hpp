#pragma once

// The rule "a font can draw every character of a fixed text": the compiler walks a constexpr tree, carries the font
// downward as LVGL inherits it, and looks every character of every constant text up in the font that draws it. A font
// whose characters it cannot tell is an error too, until the code states them (crui::font_holds, crui::glyphs_unchecked
// in crui/style.hpp). docs/glyphs.md is the page for users.
//
// Where the characters of a font come from: a font that this file draws is a constant, and its character map is read;
// a font of another file (crui::font_of) has a typography token, which that file draws it from; LVGL's own font has the
// table below.
//
// Every file reads this header, so it costs every file: nothing here is evaluated where it is read, a font is read once,
// and the text of an error is made only for a tree that has one.

#include <crui/detail/contrast.hpp>
#include <crui/detail/kids.hpp>
#include <crui/detail/mode_look.hpp>
#include <crui/detail/settings.hpp>
#include <crui/detail/theme_styles.hpp>
#include <crui/detail/utf8.hpp>
#include <crui/style.hpp>
#include <crui/tokens.hpp>

#include <lvgl/lvgl.h>

#include <cstddef>
#include <cstdint>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace crui::detail {
struct sized_source;  // crui/font.hpp
}  // namespace crui::detail

namespace crui::detail::glyphs {

// ---- the name of a font that another file draws -----------------------------------------------

// crui::font_of names a font object that its file only declares, and a style keeps no more than its address. Naming it
// instantiates names_font, which defines the function that the address finds: said_of(font_tag<F>{}, 0) returns the
// crui::detail::font_by_name of the font at F. For any other font the function has no definition, and the font counts
// as unknown.
template <const lv_font_t* F>
struct font_tag {
  template <class X>
  friend consteval auto said_of(font_tag, X);
};
template <const lv_font_t* F, class Named>
struct names_font {
  template <class X>
  friend consteval auto said_of(font_tag<F>, X) {
    return Named{};
  }
};
template <const lv_font_t* F>
concept has_a_name = requires { said_of(font_tag<F>{}, 0); };

// ---- the characters of a font -----------------------------------------------------------------

struct range {
  std::uint32_t first, last;
};

// How the characters of a font are known.
enum class origin : unsigned char {
  drawn,        // this file draws it
  named,        // crui::font_of: its token says them
  lvgl,         // LVGL's Montserrat
  stated,       // crui::font_holds
  elsewhere,    // unknown: a font that another file defines and no token names
  device,       // unknown: drawn while the program runs, or it follows a state
  needs_icons,  // unknown: its token names icons, and crui/icons.hpp is not included
};

struct font_facts {
  origin from;
  const range* ranges;  // of the characters it has, sorted
  std::size_t count;
  const lv_font_t* fallback;
  bool falls_back;
  const char* name;  // of a named font
  bool exact;        // a named font whose token lists every character

  consteval bool is_known() const { return from < origin::elsewhere; }
};

inline constexpr font_facts on_device{.from = origin::device, .ranges = nullptr, .count = 0, .fallback = nullptr, .falls_back = false, .name = nullptr, .exact = false};

// What LVGL's Montserrat holds in every size: tests/glyphs.cpp compares it with a running LVGL.
inline constexpr range lvgl_ranges[] = {
    {0x20, 0x7e},     {0xb0, 0xb0},     {0x2022, 0x2022}, {0xf001, 0xf001}, {0xf008, 0xf008}, {0xf00b, 0xf00d},
    {0xf011, 0xf011}, {0xf013, 0xf013}, {0xf015, 0xf015}, {0xf019, 0xf019}, {0xf01c, 0xf01c}, {0xf021, 0xf021},
    {0xf026, 0xf028}, {0xf03e, 0xf03e}, {0xf043, 0xf043}, {0xf048, 0xf048}, {0xf04b, 0xf04d}, {0xf051, 0xf054},
    {0xf067, 0xf068}, {0xf06e, 0xf06e}, {0xf070, 0xf071}, {0xf074, 0xf074}, {0xf077, 0xf079}, {0xf07b, 0xf07b},
    {0xf093, 0xf093}, {0xf095, 0xf095}, {0xf0c4, 0xf0c5}, {0xf0c7, 0xf0c7}, {0xf0c9, 0xf0c9}, {0xf0e0, 0xf0e0},
    {0xf0e7, 0xf0e7}, {0xf0ea, 0xf0ea}, {0xf0f3, 0xf0f3}, {0xf11c, 0xf11c}, {0xf124, 0xf124}, {0xf15b, 0xf15b},
    {0xf1eb, 0xf1eb}, {0xf240, 0xf244}, {0xf287, 0xf287}, {0xf293, 0xf293}, {0xf2ed, 0xf2ed}, {0xf304, 0xf304},
    {0xf55a, 0xf55a}, {0xf7c2, 0xf7c2}, {0xf8a2, 0xf8a2},
};

// Adds the characters from `first` to `last` to a sorted list of ranges. They mostly come in order.
consteval void add_range(auto& to, std::uint32_t first, std::uint32_t last) {
  auto at = to.end();
  while (at != to.begin() && (at - 1)->first > first) --at;
  if (at != to.begin() && (at - 1)->last + 1 >= first) {
    if ((at - 1)->last < last) (at - 1)->last = last;
  } else {
    to.insert(at, {first, last});
  }
}

consteval void add_text(auto& to, std::string_view text) {
  for (std::size_t i = 0; i < text.size();) {
    const std::uint32_t c = next_character(text, i);
    add_range(to, c, c);
  }
}

// The characters of a font that is a constant here. Its map has ranges and lists of characters, as crui/font.hpp and
// LVGL's converter write them.
consteval void add_map(auto& to, const lv_font_fmt_txt_cmap_t& map) {
  if (map.type == LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY) return add_range(to, map.range_start, map.range_start + map.range_length - 1u);
  if (map.type == LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL) {
    const auto* const places = static_cast<const std::uint8_t*>(map.glyph_id_ofs_list);
    for (std::uint32_t i = 0; i < map.range_length; ++i)
      if (i == 0 || places[i] != 0) add_range(to, map.range_start + i, map.range_start + i);
    return;
  }
  for (std::uint32_t i = 0; i < map.list_length; ++i) add_range(to, map.range_start + map.unicode_list[i], map.range_start + map.unicode_list[i]);
}

template <const lv_font_t* F>
concept is_constant = requires { typename std::integral_constant<int, static_cast<const lv_font_fmt_txt_dsc_t*>(F->dsc)->cmap_num>; };

// Whether the compiler's text for a font's address is that of LVGL's Montserrat in a size. If the compiler wrote it in
// another way, the font would be unknown, and the build would stop.
consteval bool is_montserrat(std::string_view address) {
  constexpr std::string_view family = "lv_font_montserrat_";
  const std::size_t at = address.find(family);
  if (at == std::string_view::npos) return false;
  const std::string_view size = address.substr(at + family.size());
  for (const char c : size)
    if (c < '0' || c > '9') return false;
  return !size.empty();
}

template <const lv_font_t* F>
consteval font_facts read_font() {
  std::vector<typename when_used<font_tag<F>, range>::type> ranges;
  font_facts out = on_device;
  out.from = origin::elsewhere;
  if constexpr (has_a_name<F>) {
    using named = decltype(said_of(font_tag<F>{}, 0));
    out.name = named::name;
    out.exact = !named::type->characters.empty();
    out.from = named::is_known ? origin::named : origin::needs_icons;
    if constexpr (named::is_known) add_text(ranges, named::characters());
  } else if constexpr (is_constant<F>) {
    out.from = origin::drawn;
    const auto& maps = *static_cast<const lv_font_fmt_txt_dsc_t*>(F->dsc);
    for (std::size_t i = 0; i < maps.cmap_num; ++i) add_map(ranges, maps.cmaps[i]);
    out.falls_back = !is_null(F->fallback);
    out.fallback = F->fallback;
  } else if (is_montserrat(std::meta::display_string_of(std::meta::reflect_constant(F)))) {
    out.from = origin::lvgl;
    out.ranges = lvgl_ranges;
    out.count = std::size(lvgl_ranges);
    return out;
  }
  const auto stored = std::define_static_array(ranges);
  out.ranges = stored.data();
  out.count = stored.size();
  return out;
}

// Worked out once for each font of a file.
template <const lv_font_t* F>
inline constexpr font_facts facts_of = read_font<F>();

consteval const font_facts* facts(const lv_font_t* font) {
  return &std::meta::extract<const font_facts&>(std::meta::substitute(^^facts_of, {std::meta::reflect_constant(font)}));
}

// A font of a range of sizes that follows a state (crui::bind(fonts, size)): every size holds the same characters.
template <const void* S, class D>
inline constexpr auto sized = static_cast<const typename when_used<D, sized_source>::type*>(S)->font;
template <const void* S, class D>
concept is_sized_here = requires { typename std::integral_constant<int, sized<S, D>->count>; };

template <const void* S, class D>
consteval const font_facts* read_sized() {
  if constexpr (is_sized_here<S, D>) return facts(sized<S, D>->fonts[0]);
  else return &on_device;
}
template <const void* S, class D>
inline constexpr const font_facts* sized_facts = read_sized<S, D>();

consteval bool holds(const font_facts& font, std::uint32_t c) {
  for (std::size_t i = 0; i < font.count && font.ranges[i].first <= c; ++i)
    if (c <= font.ranges[i].last) return true;
  return false;
}

// Whether LVGL draws `c` with the font, or with one that it falls back to. A line break takes no glyph, and a tab that
// of the space. It says the same as crui::undrawn_text (crui/scenario.hpp) does of a running program.
consteval bool draws(const font_facts* font, std::uint32_t c) {
  if (c == '\n' || c == '\r') return true;
  if (c == '\t') c = ' ';
  while (!holds(*font, c)) {
    if (!font->falls_back) return false;
    font = facts(font->fallback);
  }
  return true;
}

// ---- what a style says of the font ------------------------------------------------------------

// The fonts that a part of a widget may have: at rest, and in each state that names one.
struct fonts {
  const font_facts* rest = nullptr;
  bool has_rest = false;
  static constexpr std::size_t most = 12;  // LVGL's states
  const font_facts* in_state[most]{};
  lv_style_selector_t state[most]{};
  std::size_t states = 0;
  const font_facts* stated = nullptr;  // crui::font_holds
  bool has_stated = false;
  bool unchecked = false;

  // A style that comes later wins over an earlier one for the same state.
  consteval void add(lv_style_selector_t selector, const font_facts* font) {
    constexpr lv_style_selector_t state_bits = 0xffff;
    if ((selector & state_bits) == 0) {
      rest = font, has_rest = true;
      return;
    }
    std::size_t at = 0;
    while (at < states && state[at] != selector) ++at;
    if (at == most) fail("crui: the compiler checks the characters of a text in at most twelve fonts that the states of a widget name. Name fewer.");
    state[at] = selector, in_state[at] = font;
    if (at == states) ++states;
  }
  // The font `font`, or what the code states where nobody knows it.
  consteval const font_facts* known(const font_facts* font) const { return has_stated && !font->is_known() ? stated : font; }
};

// The font that crui::font_holds speaks of.
template <const char* Text>
consteval font_facts read_statement() {
  std::vector<typename when_used<std::integral_constant<const char*, Text>, range>::type> ranges;
  add_text(ranges, Text);
  const auto stored = std::define_static_array(ranges);
  font_facts out = on_device;
  out.from = origin::stated;
  out.ranges = stored.data();
  out.count = stored.size();
  return out;
}
template <const char* Text>
inline constexpr font_facts stated_facts = read_statement<Text>();

consteval const font_facts* facts_said_in(const lv_style_t* statement) {
  const auto* const said = static_cast<const lv_style_const_prop_t*>(statement->values_and_props);
  return &std::meta::extract<const font_facts&>(
      std::meta::substitute(^^stated_facts, {std::meta::reflect_constant(static_cast<const char*>(said->value.ptr))}));
}

consteval void put(fonts& to, const lv_style_t* style, lv_style_selector_t selector) {
  for (auto at = static_cast<const lv_style_const_prop_t*>(style->values_and_props); at->prop != LV_STYLE_PROP_INV; ++at)
    if (at->prop == LV_STYLE_TEXT_FONT) to.add(selector, facts(static_cast<const lv_font_t*>(at->value.ptr)));
}

template <class S>
consteval void put_style(fonts& to, const S& s, lv_style_selector_t selector) {
  if (!s.text_font.set) return;
  if (s.text_font.follows == follows_nothing) return to.add(selector, facts(s.text_font.v.v0));
  if (s.text_font.follows != follows_font_size) return to.add(selector, &on_device);
  to.add(selector, std::meta::extract<const font_facts* const&>(
                       std::meta::substitute(^^sized_facts, {std::meta::reflect_constant(s.text_font.bound), ^^S})));
}

inline constexpr lv_style_selector_t part_bits = 0xff0000;

consteval void put_layers(fonts& to, style_layers layers, lv_style_selector_t part) {
  for (const style_layer& l : layers.list()) {
    if (l.selector == glyphs_unchecked_selector) to.unchecked = true;
    else if (l.selector == font_holds_selector)
      to.stated = facts_said_in(l.style), to.has_stated = true;
    else if (!is_statement(l.selector) && (l.selector & part_bits) == part) put(to, l.style, l.selector);
  }
}

// Whether a theme names a font at all: most do not, and then no widget is looked up in it.
template <class L>
consteval bool names_a_font() {
  fonts any;
  if constexpr (L::count != 0) {
    for (std::size_t i = 0; i < L::count && !any.has_rest; ++i) put(any, theme_access::first(L::theme)[i].style, 0);
  }
  return any.has_rest;
}
template <class L>
inline constexpr bool has_fonts = names_a_font<L>();

// What theme L gives part `Part` of the widgets of a kind.
template <fixed W, lv_style_selector_t Part, class L>
consteval fonts read_kind() {
  fonts out;
  const theme_entry* const entries = theme_access::first(L::theme);
  const std::meta::info widgets = widget_classes<typename L::later>::of(W.sv());
  for (std::size_t i = 0; i < theme_access::count(L::theme); ++i)
    if ((entries[i].selector & part_bits) == Part && std::meta::reflect_constant(entries[i].widget) == widgets) put(out, entries[i].style, entries[i].selector);
  return out;
}
template <fixed W, lv_style_selector_t Part, class L>
inline constexpr fonts fonts_of_kind = read_kind<W, Part, L>();

// What theme number `mode` gives, or the last one: see look_in in crui/detail/contrast.hpp.
template <fixed W, lv_style_selector_t Part, class Looks>
consteval fonts kind_in(std::size_t mode) {
  fonts out;
  template for (constexpr auto i : indices<Looks::count>) {
    using look = typename Looks::template at<i>;
    if constexpr (has_fonts<look>) {
      if (i <= mode) out = fonts_of_kind<W, Part, look>;
    } else {
      if (i <= mode) out = {};
    }
  }
  return out;
}

// ---- what is found ----------------------------------------------------------------------------

struct finding {
  std::string_view kind;
  const char* text;
  const font_facts* font;
  std::string_view where;  // empty, or the part that draws the text
};

struct findings {
  static constexpr int most = 32;  // more than anyone reads in one error
  finding* bad = nullptr;          // room for `most`, or null to know only whether there is one
  int count = 0;
  std::size_t mode = 0;   // the theme that is walked, and the mode of a mode look
  std::size_t modes = 1;  // how many a mode look has
  const font_facts* screen = nullptr;  // the font of the screen
};

// Compared by reflection: under a sanitizer GCC 16.2 does not compare the addresses of two variable templates.
consteval bool is_same(const font_facts* a, const font_facts* b) { return std::meta::reflect_constant(a) == std::meta::reflect_constant(b); }

consteval void add(findings& f, const finding& found) {
  if (f.bad == nullptr) {
    f.count = 1;
    return;
  }
  for (int i = 0; i < f.count; ++i)
    if (f.bad[i].kind == found.kind && is_same(f.bad[i].font, found.font) && f.bad[i].where == found.where && std::string_view(f.bad[i].text) == found.text) return;
  if (f.count < findings::most) f.bad[f.count++] = found;
}

// The first character of `text` that the font has no glyph for, 0 when it has all.
consteval std::uint32_t first_undrawn(const font_facts* font, const char* text) {
  const char* at = text;
  while (*at != 0) {
    const std::size_t bytes = utf8_tail(static_cast<unsigned char>(*at)) + 1;
    std::size_t end = 0;
    while (end < bytes && at[end] != 0) ++end;
    std::size_t i = 0;
    const std::uint32_t c = next_character({at, end}, i);
    if (!draws(font, c)) return c;
    at += end;
  }
  return 0;
}

// Checks a text that is a constant; one that is empty needs no font.
consteval void judge(findings& f, std::string_view kind, const char* text, const font_facts* font, std::string_view where = {}) {
  if (*text == 0) return;
  if (!font->is_known() || first_undrawn(font, text) != 0) add(f, {kind, text, font, where});
}

// ---- the texts of a widget --------------------------------------------------------------------

// What a format may show, whatever the number: "%d km/h" is "0123456789 km/h".
consteval const char* text_of_format(const char* format) {
  std::string out;
  bool counts = false;
  for (const char* at = format; *at != 0; ++at) {
    if (*at != '%') {
      out.push_back(*at);
    } else if (*++at == '%') {
      out.push_back('%');
    } else {
      out += "0123456789";
      counts = true;
    }
  }
  return counts ? std::define_static_string(out) : contrast::no_words;  // without a number it is no format: the name of an enum
}

// What the compiler knows of a text property: the whole text, or the digits of a number that follows a state and the words
// beside it.
template <class A>
consteval const char* fixed_text(const A& a) {
  if (!a.set) return contrast::no_words;
  if (a.follows == follows_nothing) return static_cast<const char*>(a.v.v0);
  return is_null(a.bound_format) ? contrast::no_words : text_of_format(a.bound_format);
}

// What a look that follows the mode of the display gives in the mode of the walk.
template <lv_style_selector_t Part>
consteval void put_mode_look(fonts& to, findings& f, const mode_object& look) {
  if (look.modes > f.modes) f.modes = look.modes;
  for (std::size_t k = 0; k < look.per; ++k)
    if ((look.at(f.mode, k).selector & part_bits) == Part) put(to, look.at(f.mode, k).style, look.at(f.mode, k).selector);
}

// The functions of a widget take its kind and its properties, not its node: a node has a type of its own, and the
// compiler would make each function again for each.

// The fonts of part `Part` of a widget of kind W, in the order in which LVGL ranks the styles.
template <lv_style_selector_t Part, class Looks, fixed W, class P>
consteval fonts fonts_of(findings& f, const P& p, bool themed = true) {
  fonts out;
  if (themed) out = kind_in<W, Part, Looks>(f.mode);
  if (p.look.set) put_mode_look<Part>(out, f, *p.look.v.v0.object);
  template for (constexpr contrast::style_slot slot : contrast::style_slots<P>)
    if constexpr ((slot.selector & part_bits) == Part)
      if (p.[:slot.member:].has) put_style(out, p.[:slot.member:].value, slot.selector);
  if (p.style.has) put_layers(out, p.style.value.layers, Part);
  return out;
}

// A text in each font that a state gives a part of the widget.
consteval void judge_states(findings& f, std::string_view kind, const char* text, const fonts& part, std::string_view where) {
  for (std::size_t i = 0; i < part.states; ++i) judge(f, kind, text, part.known(part.in_state[i]), where);
}

// It is a widget of the screen, and takes no style of the dropdown.
inline constexpr std::string_view list_of_dropdown = "the list that it opens";

// The options, which the widget draws in `font`, and again: a roller its selected row, a dropdown the list that it opens.
template <class Looks, fixed W, class P>
consteval void judge_options(findings& f, const P& p, const font_facts* font) {
  const char* const options = fixed_text(p.options);
  judge(f, W.sv(), options, font);
  constexpr bool opens_a_list = W.sv() == "dropdown";
  constexpr std::string_view where = opens_a_list ? list_of_dropdown : "its selected row";
  const fonts again = opens_a_list ? kind_in<"dropdownlist", LV_PART_MAIN, Looks>(f.mode) : fonts_of<LV_PART_SELECTED, Looks, W>(f, p);
  const font_facts* const rest = again.has_rest ? again.known(again.rest) : opens_a_list ? f.screen : font;
  if (!is_same(rest, font)) judge(f, W.sv(), options, rest, where);
  judge_states(f, W.sv(), options, again, where);
}

template <class Looks, fixed W, class P>
consteval void judge_placeholder(findings& f, const P& p, const font_facts* font) {
  constexpr std::string_view where = "its placeholder";
  const char* const hint = fixed_text(p.placeholder_text);
  const fonts part = fonts_of<LV_PART_TEXTAREA_PLACEHOLDER, Looks, W>(f, p);
  judge(f, W.sv(), hint, part.has_rest ? part.known(part.rest) : font, where);
  judge_states(f, W.sv(), hint, part, where);
}

// Every fixed text that a widget draws itself, in the font `font`.
template <class Looks, fixed W, class P>
consteval void judge_texts(findings& f, const P& p, const font_facts* font) {
  if constexpr (requires { p.text; }) judge(f, W.sv(), fixed_text(p.text), font);
  if constexpr (requires { p.text_static; }) judge(f, W.sv(), fixed_text(p.text_static), font);
  if constexpr (requires { p.options; }) judge_options<Looks, W>(f, p, font);
  if constexpr (requires { p.placeholder_text; }) judge_placeholder<Looks, W>(f, p, font);
}

// ---- the walk ---------------------------------------------------------------------------------

template <class Looks, class N>
consteval void walk(findings& f, const N& n, const font_facts* under);

template <class Looks, class N>
consteval void walk_kids(findings& f, const N& n, const font_facts* under) {
  template for (constexpr auto m : contrast::kids_in<N>)
    if constexpr (contrast::holds_text<std::remove_cvref_t<decltype(n.kids.[:m:])>>) walk<Looks>(f, n.kids.[:m:], under);
}

// A page of another file is checked in its own file, with the font of the screen: that is what it must be shown with.
template <class Looks, class N>
consteval void walk_arms(findings& f, const N& n, const font_facts* under) {
  template for (constexpr auto m : kid_members<std::remove_cvref_t<decltype(n.arms)>>) {
    const auto& arm = n.arms.[:m:];
    using shows = std::remove_cv_t<std::remove_pointer_t<decltype(arm.tree)>>;  // void for an arm that shows nothing
    if constexpr (requires { arm.tree->kids; }) walk<Looks>(f, *arm.tree, under);
    else if constexpr (!std::is_void_v<shows>)
      if (!is_same(under, f.screen)) add(f, {"page", contrast::no_words, under, {}});
  }
}

template <class Looks, class N>
consteval void walk_in(findings& f, const N& n, const font_facts* font) {
  if constexpr (contrast::draws_text(N::kind.sv())) judge_texts<Looks, N::kind>(f, n.p, font);
  walk_kids<Looks>(f, n, font);
}

// A widget, and what is in it, in its font at rest and in that of each state that names one.
template <class Looks, class N>
consteval void walk_widget(findings& f, const N& n, const font_facts* under) {
  const fonts own = fonts_of<LV_PART_MAIN, Looks, N::kind>(f, n.p, n.how != start::group);
  if (own.unchecked) return;
  walk_in<Looks>(f, n, own.known(own.has_rest ? own.rest : under));
  for (std::size_t i = 0; i < own.states; ++i) walk_in<Looks>(f, n, own.known(own.in_state[i]));
}

template <class Looks, class N>
consteval void walk(findings& f, const N& n, const font_facts* under) {
  if constexpr (is_node<N>) walk_widget<Looks>(f, n, under);
  else if constexpr (requires { n.arms; }) walk_arms<Looks>(f, n, under);
  else if constexpr (requires { n.kids; }) walk_kids<Looks>(f, n, under);
}

template <class Looks, class N>
consteval void find(findings& f, const N& n) {
  f.modes = Looks::count;  // a mode look in the tree may say more
  for (f.mode = 0; f.mode < f.modes; ++f.mode) {
    const fonts screen = kind_in<"screen", LV_PART_MAIN, Looks>(f.mode);
    f.screen = screen.has_rest ? screen.rest : facts(LV_FONT_DEFAULT);
    walk<Looks>(f, n, f.screen);
  }
}

// ---- the message ------------------------------------------------------------------------------

// Templates, so that only a tree with a problem pays for its text.

consteval bool is_private(std::integral auto c) { return c >= 0xe000 && c <= 0xf8ff; }  // where icon fonts have their characters

// The characters of a text that the font has no glyph for, each once.
consteval auto undrawn_in(const auto& f) {
  std::vector<std::uint32_t> out;
  const std::string_view text = f.text;
  for (std::size_t i = 0; i < text.size();) {
    const std::uint32_t c = next_character(text, i);
    bool is_new = !draws(f.font, c);
    for (const std::uint32_t o : out) is_new = is_new && o != c;
    if (is_new) out.push_back(c);
  }
  return out;
}

// "'\u0105' (U+0105)": an icon has no picture in a message, so only its number.
consteval std::string list_of(const auto& characters) {
  std::string out;
  for (const auto c : characters) out += (out.empty() ? "" : ", ") + (is_private(c) ? std::string{} : "'" + utf8_of(c) + "' ") + "(U+" + hex(c) + ")";
  return out;
}

consteval std::string plain(const auto& characters) {
  std::string out;
  for (const auto c : characters) out += utf8_of(c);
  return out;
}

consteval std::string named(const auto& f) {
  std::string text;
  for (const char* at = f.text; *at != 0; ++at) *at == '\n' ? text += "\\n" : text += *at;
  const std::string what = "the " + str(f.kind);
  return contrast::is_icon(f.text) ? what + " that shows an icon" : what + " '" + text + "'";
}

// Read letter by letter: under a sanitizer GCC 16.2 does not compare the address of a stored text with null, as the
// constructor of std::string does.
consteval std::string name_of_token(const auto& font) {
  std::string out;
  for (const char* at = font.name; *at != 0; ++at) out.push_back(*at);
  return out;
}

consteval std::string font_name(const auto& font) {
  if (font.from == origin::named) return "the font " + name_of_token(font);
  if (font.from == origin::lvgl) return "LVGL's own font Montserrat";
  if (font.from == origin::stated) return "its font (crui::font_holds)";
  return "its font";
}

// The characters as a token file holds them: outside ASCII by number, because a text that #embed reads is ASCII.
consteval std::string in_json(const auto& characters) {
  std::string out;
  for (const auto c : characters) {
    const bool is_ascii = c < 0x80;
    if (c == '"' || c == '\\') out += '\\';
    out += is_ascii ? utf8_of(c) : "\\u" + hex(c);
  }
  return out;
}

// What to add to the token of a font that has one.
consteval std::string token_remedy(const auto& font, const auto& missing) {
  std::string key;
  if (is_private(missing.front())) key = "\"icons\": \"...\", with the names of the icons";
  else if (font.exact) key = "\"characters\": \"..." + in_json(missing) + "\"";
  else key = "\"extra_characters\": \"" + in_json(missing) + "\"";
  return " to the typography token " + name_of_token(font) + ": \"$extensions\": {\"" + str(vendor_key) + "\": {" + key + "}}.";
}

// What to draw a font of this file with.
consteval std::string drawing_remedy(const auto& missing, std::string_view them) {
  if (is_private(missing.front())) return "Name the icon where the font is drawn: crui::glyphs<\"...\">.";
  return "Draw the font with " + str(them) + ": crui::ascii_plus<\"" + plain(missing) + "\"> as the characters of its crui::typeface or crui::font.";
}

// What to do about LVGL's own font, which nothing can be added to.
consteval std::string other_font_remedy(const auto& missing, std::string_view them) {
  if (is_private(missing.front())) return "Draw the icons in a font of your own and name it: .style = {.text_font = ...} (docs/icons.md).";
  return "Give the text a font of your own that has " + str(them) + ": .style = {.text_font = ...} (docs/fonts.md).";
}

// How to give the font its characters.
consteval std::string remedy(const auto& f, const auto& missing) {
  if (f.where == list_of_dropdown)
    return "The list is a widget of its own, in the font of the screen. Give it another in the theme: .dropdownlist = {.style = {.text_font = ...}} (docs/themes.md).";
  const std::string them = missing.size() == 1 ? "it" : "them";
  switch (f.font->from) {
    case origin::named: return "Add " + them + token_remedy(*f.font, missing);
    case origin::lvgl: return other_font_remedy(missing, them);
    case origin::stated: return "Name " + them + " in crui::font_holds if the font has " + them + ".";
    default: return drawing_remedy(missing, them);
  }
}

consteval std::string why_unknown(const auto& font) {
  if (font.from == origin::device) return "its font is drawn while the program runs, or follows a state";
  if (font.from == origin::needs_icons) return "the token of its font " + name_of_token(font) + " names icons, and this file does not include <crui/icons.hpp>";
  return "its font is defined in another file, and no typography token names it";
}

consteval std::string message(const auto& f) {
  if (f.kind == "page")
    return "crui: a page of another file is checked in its own file, with the font of the screen, and this crui::shown stands in another font. "
           "Leave the .text_font of the widgets around it as it is, and give each page its own. If each page names its fonts, say so: "
           ".style = ... | crui::glyphs_unchecked<\"each page names its fonts\">.";
  const std::string who = named(f);
  const std::string where = f.where.empty() ? "" : " in " + str(f.where);
  if (!f.font->is_known())
    return "crui: the compiler cannot tell whether " + who + " can be drawn whole" + where + ": " + why_unknown(*f.font) +
           (f.font->from == origin::needs_icons ? std::string(". Include it.") :
            ". Say which characters the font holds: .style = ... | crui::font_holds(\"0123456789\"). If nothing can be said, say why: "
            "crui::glyphs_unchecked<\"the file holds every letter of Europe\">.");
  const auto missing = undrawn_in(f);
  return "crui: " + who + " cannot be drawn whole" + where + ": " + font_name(*f.font) + " has no " + list_of(missing) + ". " + remedy(f, missing);
}

template <class Looks, class N>
consteval std::string messages(const N& n) {
  finding bad[findings::most]{};
  findings f{.bad = bad};
  find<Looks>(f, n);
  std::string all;
  for (int i = 0; i < f.count; ++i) all += (i == 0 ? "" : "\n") + message(bad[i]);
  return all;
}

template <class Looks, const auto& Tree>
consteval bool has_every_glyph() {
  findings f;
  find<Looks>(f, Tree);
  return f.count == 0;
}
// A variable, so that the compiler walks the tree once: a call with constant arguments in a template is worked out twice.
template <class Looks, const auto& Tree>
inline constexpr bool drawable = has_every_glyph<Looks, Tree>();

// Every fixed text of the tree with a character that its font cannot draw, one message a line; empty when there is none.
template <const auto& Tree, class Program>
consteval std::string_view problems() {
  if constexpr (!project<Program>.rules.undrawn_text && contrast::holds_text<std::remove_cvref_t<decltype(Tree)>>) {
    using looks = contrast::looks_of<contrast::program_themes<Program>>;
    if constexpr (!drawable<looks, Tree>) return std::define_static_string(messages<looks>(Tree));
  }
  return {};
}

// Worked out once for a tree, wherever it is mounted.
template <const auto& Tree, class Program = override>
inline constexpr std::string_view undrawn = problems<Tree, Program>();

}  // namespace crui::detail::glyphs
