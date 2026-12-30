#pragma once

// Design tokens: a W3C Design Tokens (DTCG) JSON file becomes a typed constexpr value.
//
//   constexpr char tokens_json[] = {
//   #embed "tokens.json"
//       , 0};
//   constexpr auto tok = crui::tokens<tokens_json>;
//
//   crui::box({.style = {.bg_color = tok.color.surface, .radius = tok.radius.md}})
//
// Reflection generates a struct for every token group, with one member per token.
// A token is a crui::token<T>: a color holds an lv_color_t, a dimension a crui::length,
// a duration a crui::duration, a shadow a crui::shadow_token, and so on. It converts to
// its plain value, and it is what a style accepts (see crui/style.hpp).
// Aliases such as "{color.primary}" are resolved. A token that cannot be read, or an
// alias that points nowhere, is a compile error. A misspelled token name is too,
// because it is a struct member.

#include <crui/config.hpp>
#include <crui/detail/api.hpp>
#include <crui/detail/fixed_string.hpp>
#include <crui/detail/settings.hpp>
#include <crui/detail/utf8.hpp>
#include <crui/json.hpp>
#include <crui/token_types.hpp>
#include <crui/units.hpp>
#include <crui/values.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace crui {

namespace detail {

// The composite types, from shadow to gradient, stay together: check_forms tests the range.
enum class token_type {
  none, color, dimension, duration, number, font_weight, string,
  cubic_bezier, shadow, border, typography, transition, gradient,
  unsupported
};

consteval token_type token_type_of(std::string_view t) {
  struct entry {
    std::string_view name;
    token_type type;
  };
  for (const entry& e : {entry{"color", token_type::color},
                         entry{"dimension", token_type::dimension},
                         entry{"duration", token_type::duration},
                         entry{"number", token_type::number},
                         entry{"fontWeight", token_type::font_weight},
                         entry{"fontFamily", token_type::string},
                         entry{"string", token_type::string},
                         entry{"strokeStyle", token_type::string},
                         entry{"cubicBezier", token_type::cubic_bezier},
                         entry{"shadow", token_type::shadow},
                         entry{"border", token_type::border},
                         entry{"typography", token_type::typography},
                         entry{"transition", token_type::transition},
                         entry{"gradient", token_type::gradient}})
    if (e.name == t) return e.type;
  return token_type::unsupported;
}

// The value type of a token, or a null reflection for a $type this file does not know.
consteval std::meta::info token_value_type(token_type t) {
  struct entry {
    token_type type;
    std::meta::info value;
  };
  for (const entry& e : {entry{token_type::color, ^^lv_color_t},
                         entry{token_type::dimension, ^^length},
                         entry{token_type::duration, ^^duration},
                         entry{token_type::number, ^^double},
                         entry{token_type::font_weight, std::meta::dealias(^^::int32_t)},
                         entry{token_type::string, ^^std::string_view},
                         entry{token_type::cubic_bezier, ^^bezier},
                         entry{token_type::shadow, ^^shadow_token},
                         entry{token_type::border, ^^border_token},
                         entry{token_type::typography, ^^typography_token},
                         entry{token_type::transition, ^^transition_token},
                         entry{token_type::gradient, ^^gradient_token}})
    if (e.type == t) return e.value;
  return {};
}

// The member type of a token: token<value type>.
consteval std::meta::info token_cpp_type(token_type t) {
  const auto v = token_value_type(t);
  return v == std::meta::info{} ? v : std::meta::substitute(^^token, {v});
}

[[noreturn]] consteval void token_fail(std::string_view what) {
  fail("crui: design tokens: " + str(what));
}

// The path "group.token" of the token that holds the text `inside`, or an empty text: made only for a message, by
// a search of the document, so that reading a token costs nothing for it.
consteval std::string token_path(json::value group, std::string_view inside) {
  for (const json::member m : group.members()) {
    if (m.key.starts_with("$") || inside.data() < m.text.data() || inside.data() >= m.text.data() + m.text.size()) continue;
    if (json::value{m.text}["$value"]) return std::string(m.key);
    const auto within = token_path(json::value{m.text}, inside);
    return within.empty() ? within : join({m.key, ".", within});
  }
  return {};
}

// The documents a reader resolves aliases in: the file that is read, then the files it refers to
// (crui::tokens_over), in that order. A plain token file has no references.
inline constexpr std::size_t most_token_references = 4;  // Signal's two modes and a library's file, with room

struct token_scope {
  json::value root;
  std::array<json::value, most_token_references> refs{};
  std::size_t ref_count = 0;

  // A document on its own: what the plain reader, the tests and a value with no document pass.
  constexpr token_scope(json::value document) : root(document) {}  // NOLINT: implicit on purpose
  constexpr token_scope(json::value document, std::array<json::value, most_token_references> references, std::size_t count)
      : root(document), refs(references), ref_count(count) {}
};

// The scope of the documents `Src`, worked out once.
template <class Src>
inline constexpr token_scope scope_of = Src::scope();

// A message about the token that holds the text `inside`, which is part of the document `root`.
[[noreturn]] consteval void token_fail_in(const token_scope& root, std::string_view inside,
                                          std::initializer_list<std::string_view> what) {
  auto path = token_path(root.root, inside);
  for (std::size_t i = 0; path.empty() && i < root.ref_count; ++i) path = token_path(root.refs[i], inside);
  fail(join({"crui: design tokens: ", path.empty() ? "" : "'", path, path.empty() ? "" : "': ", join(what)}));
}

// The key of the vendor data in "$extensions": reverse domain name, as the Design Tokens Format
// recommends (5.2.3). The one place it is written.
inline constexpr std::string_view vendor_key = "io.github.cppreflectui";

// What a group holds under "$extensions" for CppReflectUI: an LVGL value by name, such as
// "flex_flow": "row", or a size in percent, "width": "50%". One string token for each key.
// (A group struct has it as the member `cppreflectui_vendor`, only when the file has the data.)
inline constexpr std::string_view vendor_member = "cppreflectui_vendor";

// "$extends" is part of the standard and not read yet: a group that has it gets this member, and
// a look of the group is an error that says so.
struct unsupported_extends {
  std::string_view target;
};
inline constexpr std::string_view extends_member = "cppreflectui_extends";

// The document without the trailing NUL that the #embed idiom adds.
template <const auto& Doc>
consteval std::string_view token_text() {
  std::string_view s{Doc, std::size(Doc)};
  while (!s.empty() && s.back() == '\0') s.remove_suffix(1);
  return s;
}

template <const auto& Doc>
consteval json::value token_root() {
  const auto v = json::value::parse(token_text<Doc>());
  if (!v || !v->is(json::kind::object)) token_fail("the document is not a JSON object");
  return *v;
}

struct resolved_token {
  json::value value;
  token_type type = token_type::none;
};

consteval resolved_token resolve_token(const token_scope& root, json::value token, token_type inherited,
                                       int depth = 0);

// Where a path leads in one document: the object there, and the "$type" of the groups on the way.
struct path_end {
  json::value at;
  token_type type = token_type::none;
};

consteval path_end walk_path(json::value document, std::string_view path) {
  json::value at = document;
  token_type type = token_type::none;
  while (true) {
    const auto dot = path.find('.');
    at = at[path.substr(0, dot)];
    if (!at.is(json::kind::object)) return {};
    if (auto t = at["$type"]) type = token_type_of(t.string());
    if (dot == std::string_view::npos) return {at, type};
    path.remove_prefix(dot + 1);
  }
}

// The token that an alias names: in the file first, then in each file it refers to, in order
// (crui::tokens_over). A group at the path in one file hides no token at that path in another.
consteval path_end find_token(const token_scope& root, std::string_view alias) {
  const auto path = alias.substr(1, alias.size() - 2);
  if (const auto own = walk_path(root.root, path); own.at["$value"]) return own;
  for (std::size_t i = 0; i < root.ref_count; ++i)
    if (const auto found = walk_path(root.refs[i], path); found.at["$value"]) return found;
  return {};
}

// Whether any document holds a group, not a token, at the path of the alias.
consteval bool names_a_group(const token_scope& root, std::string_view alias) {
  const auto path = alias.substr(1, alias.size() - 2);
  if (walk_path(root.root, path).at) return true;
  for (std::size_t i = 0; i < root.ref_count; ++i)
    if (walk_path(root.refs[i], path).at) return true;
  return false;
}

inline constexpr int most_aliases_in_a_row = 8;

// The chain of aliases is too long, or it comes back to its start: a real circle.
[[noreturn]] consteval void fail_alias_chain(const token_scope& root, std::string_view alias) {
  const auto most_hops = 64;
  auto next = alias;
  bool circle = false;
  for (int hop = 0; hop < most_hops && !circle; ++hop) {
    const auto value = find_token(root, next).at["$value"];
    if (!value.is(json::kind::string) || !value.string().starts_with("{")) break;
    next = value.string();
    circle = next == alias;
  }
  if (circle) token_fail_in(root, alias, {"the alias ", alias, " goes in a circle."});
  token_fail_in(root, alias, {"the alias ", alias, " follows more than ", decimal(most_aliases_in_a_row),
                              " aliases in a row, the most CppReflectUI follows. Point the first alias of the chain nearer its value."});
}

[[noreturn]] consteval void fail_missing_target(const token_scope& root, std::string_view alias) {
  if (names_a_group(root, alias)) token_fail_in(root, alias, {"the alias ", alias, " points at a group, not a token."});
  if (root.ref_count == 0) token_fail_in(root, alias, {"the alias ", alias, " points at nothing."});
  token_fail_in(root, alias, {"the alias ", alias, " points at nothing, in this file or in the ", decimal(root.ref_count),
                              root.ref_count == 1 ? " file it refers to." : " files it refers to."});
}

consteval resolved_token follow_alias(const token_scope& root, std::string_view alias, int depth) {
  if (depth > most_aliases_in_a_row) fail_alias_chain(root, alias);
  const auto found = find_token(root, alias);
  if (!found.at) fail_missing_target(root, alias);
  return resolve_token(root, found.at, found.type, depth + 1);
}

consteval resolved_token resolve_token(const token_scope& root, json::value token, token_type inherited,
                                       int depth) {
  const auto v = token["$value"];
  auto type = inherited;
  if (auto t = token["$type"]) type = token_type_of(t.string());
  if (v.is(json::kind::string) && v.string().starts_with("{") && v.string().ends_with("}")) {
    const auto target = follow_alias(root, v.string(), depth);
    return {target.value, type == token_type::none ? target.type : type};
  }
  return {v, type};
}

// Whether a member of a group is a group or a token: "$type", "$description" and the like are not.
consteval bool is_group_or_token(json::member m) {
  if (m.key.starts_with("$")) return false;
  if (!json::value{m.text}.is(json::kind::object))
    token_fail("'" + str(m.key) + "' is neither a group nor a token");
  return true;
}

// Whether a member of a group becomes a struct member: a sub-group, or a token of
// a supported type. "$type", "$description" and the like are not members.
consteval bool token_member_used(const token_scope& root, json::member m, token_type inherited) {
  if (!is_group_or_token(m)) return false;
  const json::value child{m.text};
  if (!child["$value"]) return true;
  return token_cpp_type(resolve_token(root, child, inherited).type) != std::meta::info{};
}

// A color with an alpha: the object form has an "alpha" member, the form before 2025.10 is #rrggbbaa.
consteval bool has_alpha(json::value v) {
  // A search of the text: a color object has no string that could say "alpha" but its key.
  if (v.is(json::kind::object)) return v.text().find("\"alpha\"") != std::string_view::npos;
  return v.is(json::kind::string) && v.string().starts_with("#") && v.string().size() == 9;
}

// The member type of a token: token<value type>, and token<rgba_color> for a color with alpha.
consteval std::meta::info token_member_type(const resolved_token& resolved) {
  if (resolved.type == token_type::color && has_alpha(resolved.value))
    return std::meta::substitute(^^token, {^^rgba_color});
  return token_cpp_type(resolved.type);
}

// The value that starts at `offset` in `doc`. The offset comes from a value of the
// same document.
consteval json::value value_at(std::string_view doc, std::size_t offset)
  pre(offset < doc.size())
{
  return json::value{doc.substr(offset, json::detail::skip_value(doc, offset) - offset)};
}

// A JSON key as a C++ member name: "primary-500" -> primary_500, "2xl" -> _2xl.
consteval std::string token_member_name(std::string_view key) {
  std::string out;
  for (char c : key) out.push_back(is_name_char(c) ? c : '_');
  if (out.empty() || json::detail::is_digit(out[0])) out.insert(out.begin(), '_');
  if (is_keyword(out)) out.push_back('_');
  return out;
}

template <class Src, std::size_t Offset, token_type Inherited>
struct token_group;

// The struct of the vendor data of a group: a string token for each key.
template <class Src, std::size_t Offset>
struct vendor_group;

template <class Src, std::size_t Offset>
using vendor_group_t = typename vendor_group<Src, Offset>::type;

// The vendor object of a group, or a null value.
consteval json::value vendor_object(json::value group) {
  const auto extensions = group["$extensions"];
  if (!extensions.is(json::kind::object)) return {};
  return extensions[vendor_key];
}

template <class Src, std::size_t Offset, token_type Inherited>
using token_group_t = typename token_group<Src, Offset, Inherited>::type;

// The members that follow the tokens of a group: its vendor data, and "$extends" for a group that has it.
template <class Src>
consteval void add_group_extras(std::vector<std::meta::info>& specs, json::value group) {
  if (const auto mine = vendor_object(group); mine.is(json::kind::object)) {
    const auto at = static_cast<std::size_t>(mine.text().data() - Src::text().data());
    specs.push_back(std::meta::data_member_spec(
        std::meta::dealias(std::meta::substitute(^^vendor_group_t, {^^Src, std::meta::reflect_constant(at)})),
        {.name = vendor_member}));
  }
  if (group["$extends"]) specs.push_back(std::meta::data_member_spec(^^unsupported_extends, {.name = extends_member}));
}

// The members of the struct for the group that starts at `offset` in the document.
template <class Src>
consteval std::vector<std::meta::info> token_specs(std::size_t offset, token_type inherited) {
  const auto doc = Src::text();
  const token_scope& root = scope_of<Src>;
  const auto group = value_at(doc, offset);
  if (auto t = group["$type"]) inherited = token_type_of(t.string());

  std::vector<std::string> names;
  std::vector<std::meta::info> specs;
  for (const json::member m : group.members()) {
    if (!is_group_or_token(m)) continue;

    const json::value child{m.text};
    std::meta::info type;
    if (child["$value"]) {
      type = token_member_type(resolve_token(root, child, inherited));
      if (type == std::meta::info{}) continue;
    } else {
      const auto child_offset = static_cast<std::size_t>(m.text.data() - doc.data());
      type = std::meta::dealias(std::meta::substitute(
          ^^token_group_t, {^^Src, std::meta::reflect_constant(child_offset), std::meta::reflect_constant(inherited)}));
    }

    auto name = token_member_name(m.key);
    for (const auto& n : names)
      if (n == name) token_fail("two tokens in one group are both called '" + name + "'");
    specs.push_back(std::meta::data_member_spec(type, {.name = name}));
    names.push_back(std::move(name));
  }
  add_group_extras<Src>(specs, group);
  return specs;
}

template <class Src>
consteval std::vector<std::meta::info> vendor_specs(std::size_t offset) {
  const auto object = value_at(Src::text(), offset);
  std::vector<std::meta::info> specs;
  for (const json::member m : object.members()) {
    if (!json::value{m.text}.is(json::kind::string))
      token_fail("the value of '" + str(m.key) + "' in $extensions '" + str(vendor_key) +
                 "' is not a string. Write an LVGL value by its name (\"flex_flow\": \"row\") or a size in percent (\"width\": \"50%\")");
    specs.push_back(std::meta::data_member_spec(^^token<std::string_view>, {.name = token_member_name(m.key)}));
  }
  return specs;
}

template <class Src, std::size_t Offset>
struct vendor_group {
  struct type;
  consteval { std::meta::define_aggregate(^^type, vendor_specs<Src>(Offset)); }
};

template <class Src, std::size_t Offset, token_type Inherited>
struct token_group {
  struct type;
  consteval { std::meta::define_aggregate(^^type, token_specs<Src>(Offset, Inherited)); }
};

// ---- reading values ---------------------------------------------------------

// Stops at the first character of `s` after the # that is not a hex digit.
consteval void check_hex_digits(const token_scope& root, std::string_view s) {
  for (std::size_t i = 1; i < s.size(); ++i)
    if (hex_digit(s[i]) < 0)
      token_fail_in(root, s, {"the color '", s, "' has the character '", s.substr(i, 1),
                              "', which is not a hex digit. Write it as #rgb or #rrggbb."});
}

consteval lv_color_t color_from_hex(const token_scope& root, std::string_view s);

// A color that is not in a document: a message cannot say which token it is in.
consteval lv_color_t color_from_hex(std::string_view s) { return color_from_hex(json::value{}, s); }

consteval lv_color_t color_from_hex(const token_scope& root, std::string_view s) {
  if (s.starts_with("#") && s.size() == 9) {
    check_hex_digits(root, s);
    token_fail_in(root, s, {"the color '", s, "' has an alpha channel, which a color token does not carry. ",
                            "Write it as #rrggbb and give the opacity its own token."});
  }
  if (!s.starts_with("#") || (s.size() != 4 && s.size() != 7))
    token_fail_in(root, s, {"the color '", s, "' is not #rgb or #rrggbb."});
  check_hex_digits(root, s);
  const auto channel = [&](std::size_t i) {
    return s.size() == 4 ? hex_digit(s[1 + i]) * 17
                         : hex_digit(s[1 + 2 * i]) * 16 + hex_digit(s[2 + 2 * i]);
  };
  lv_color_t c{};
  c.red = static_cast<std::uint8_t>(channel(0));
  c.green = static_cast<std::uint8_t>(channel(1));
  c.blue = static_cast<std::uint8_t>(channel(2));
  return c;
}

consteval std::int32_t rounded(double v) {
  return static_cast<std::int32_t>(v < 0 ? v - 0.5 : v + 0.5);
}

// A number with a unit, written "8px" or {"value": 8, "unit": "px"}.
struct quantity {
  double value = 0;
  std::string_view unit;
};

consteval quantity read_quantity(const token_scope& root, json::value v) {
  if (v.is(json::kind::object)) return {v["value"].number(), v["unit"].string()};
  if (v.is(json::kind::number)) return {v.number(), {}};
  if (!v.is(json::kind::string)) token_fail_in(root, v.text(), {"a dimension or duration must be a string or an object."});
  const auto s = v.string();
  const auto n = json::detail::number_length(s);
  if (n == 0) token_fail_in(root, s, {"'", s, "' has no number before its unit."});
  return {json::value{s.substr(0, n)}.number(), s.substr(n)};
}

// read_token(type, root, value): one overload per token type. `root` is the
// document, for aliases inside composite tokens.
template <class T>
using read_as = std::type_identity<T>;

consteval lv_color_t read_token(read_as<lv_color_t>, const token_scope& root, json::value v) {
  if (v.is(json::kind::string)) return color_from_hex(root, v.string());
  if (auto hex = v["hex"]) return color_from_hex(root, hex.string());
  const auto parts = v["components"];
  if (parts.size() != 3)
    token_fail_in(root, v.text(), {"a color needs a hex string or three components, and this one has ",
                                   parts.size() == 0 ? "none" : decimal(parts.size()), "."});
  lv_color_t c{};
  c.red = static_cast<std::uint8_t>(rounded(parts.at(0).number() * 255));
  c.green = static_cast<std::uint8_t>(rounded(parts.at(1).number() * 255));
  c.blue = static_cast<std::uint8_t>(rounded(parts.at(2).number() * 255));
  return c;
}

consteval rgba_color read_token(read_as<rgba_color>, const token_scope& root, json::value v) {
  if (v.is(json::kind::object))
    return {read_token(read_as<lv_color_t>{}, root, v), static_cast<std::uint8_t>(rounded(v["alpha"].number() * 255))};
  const auto s = v.string();
  check_hex_digits(root, s);
  const auto rgb = color_from_hex(root, s.substr(0, 7));
  return {rgb, static_cast<std::uint8_t>(hex_digit(s[7]) * 16 + hex_digit(s[8]))};
}

consteval length read_token(read_as<length>, const token_scope& root, json::value v) {
  const auto q = read_quantity(root, v);
  if (q.unit == "px" || q.unit.empty()) return length::px(rounded(q.value));
  if (q.unit == "rem") return length::px(rounded(q.value * 16));
  if (q.unit == "%") return length{percent{rounded(q.value)}};
  token_fail_in(root, v.text(), {"the dimension unit '", q.unit, "' is not px, rem or %."});
}

consteval duration read_token(read_as<duration>, const token_scope& root, json::value v) {
  const auto q = read_quantity(root, v);
  if (q.unit == "ms" || q.unit.empty()) return {static_cast<std::uint32_t>(rounded(q.value))};
  if (q.unit == "s") return {static_cast<std::uint32_t>(rounded(q.value * 1000))};
  token_fail_in(root, v.text(), {"the duration unit '", q.unit, "' is not ms or s."});
}

consteval double read_token(read_as<double>, const token_scope& root, json::value v) {
  if (!v.is(json::kind::number)) token_fail_in(root, v.text(), {"a number token must be a JSON number."});
  return v.number();
}

consteval std::int32_t read_token(read_as<std::int32_t>, const token_scope& root, json::value v) {
  if (v.is(json::kind::number)) return rounded(v.number());
  if (v.string() == "normal") return 400;
  if (v.string() == "bold") return 700;
  token_fail_in(root, v.text(), {"the font weight '", v.string(), "' is not a number, normal or bold."});
}

// A text of a token file as an object of its own. A view into the file would make a program that stores its
// tokens store the whole file.
consteval std::string_view kept_text(std::string_view text) { return {std::define_static_string(text), text.size()}; }

consteval std::string_view read_token(read_as<std::string_view>, const token_scope&, json::value v) {
  // A font family may be a list of fallbacks: the first one is used.
  if (v.is(json::kind::array)) return kept_text(v.at(0).string());
  if (v.is(json::kind::object)) return "custom";  // a strokeStyle written as an object
  return kept_text(v.string());
}

consteval bezier read_token(read_as<bezier>, const token_scope& root, json::value v) {
  if (!v.is(json::kind::array))
    token_fail_in(root, v.text(), {"a cubicBezier token must be a list of four numbers, and this one is not a list."});
  if (v.size() != 4)
    token_fail_in(root, v.text(), {"a cubicBezier token must be a list of four numbers, and this one has ", decimal(v.size()), "."});
  return {v.at(0).number(), v.at(1).number(), v.at(2).number(), v.at(3).number()};
}

// A part of a composite token. It may be a literal or an alias to another token.
template <class T>
consteval T read_part(const token_scope& root, json::value owner, std::string_view what) {
  const auto v = owner[what];
  if (!v) token_fail_in(root, owner.text(), {"this composite token has no '", what, "'. Add it."});
  if (v.is(json::kind::string) && v.string().starts_with("{") && v.string().ends_with("}"))
    return read_token(read_as<T>{}, root, follow_alias(root, v.string(), 0).value);
  return read_token(read_as<T>{}, root, v);
}

consteval shadow_token read_token(read_as<shadow_token>, const token_scope& root, json::value v) {
  const auto s = v.is(json::kind::array) ? v.at(0) : v;
  return {read_part<lv_color_t>(root, s, "color"),
          read_part<length>(root, s, "offsetX"),
          read_part<length>(root, s, "offsetY"),
          read_part<length>(root, s, "blur"),
          read_part<length>(root, s, "spread")};
}

consteval border_token read_token(read_as<border_token>, const token_scope& root, json::value v) {
  return {read_part<lv_color_t>(root, v, "color"),
          read_part<length>(root, v, "width"),
          read_part<std::string_view>(root, v, "style")};
}

consteval typography_token read_token(read_as<typography_token>, const token_scope& root, json::value v) {
  return {read_part<std::string_view>(root, v, "fontFamily"),
          read_part<length>(root, v, "fontSize"),
          read_part<std::int32_t>(root, v, "fontWeight"),
          read_part<length>(root, v, "letterSpacing"),
          read_part<double>(root, v, "lineHeight")};
}

consteval transition_token read_token(read_as<transition_token>, const token_scope& root, json::value v) {
  return {read_part<duration>(root, v, "duration"),
          read_part<duration>(root, v, "delay"),
          read_part<bezier>(root, v, "timingFunction")};
}

consteval gradient_token read_token(read_as<gradient_token>, const token_scope& root, json::value v) {
  gradient_token g{};
  if (!v.is(json::kind::array))
    token_fail_in(root, v.text(), {"a gradient token must be a list of at most eight stops, and this one is not a list."});
  if (v.size() > g.stops.size())
    token_fail_in(root, v.text(), {"a gradient token must be a list of at most eight stops, and this one has ", decimal(v.size()), "."});
  for (; g.count < v.size(); ++g.count) {
    const auto stop = v.at(g.count);
    g.stops[g.count] = {read_part<lv_color_t>(root, stop, "color"),
                        read_part<double>(root, stop, "position")};
  }
  return g;
}

template <class T>
inline constexpr bool is_token_leaf = false;
template <class T>
inline constexpr bool is_token_leaf<token<T>> = true;

template <class T>
struct token_payload;
template <class T>
struct token_payload<token<T>> {
  using type = T;
};

// ---- the forms before Design Tokens Format 2025.10 -----------------------------------------

// Whether `v` is written in a form that the standard replaced, for a value of type `kind`:
// "#22201c" for a color, "8px" or a bare number for a dimension or a duration.
consteval bool is_legacy_form(token_type kind, json::value v) {
  const bool alias = v.is(json::kind::string) && v.string().starts_with("{");
  switch (kind) {
    case token_type::color: return v.is(json::kind::string) && !alias;
    case token_type::dimension:
    case token_type::duration: return (v.is(json::kind::string) && !alias) || v.is(json::kind::number);
    default: return false;
  }
}

// A channel of a color as the standard writes it: 0 to 1, in at most three decimals ("0.2", "1", "0.133").
consteval std::string channel_text(int channel) {
  const auto thousandths = static_cast<std::size_t>(channel) * 1000 / 255 + (static_cast<std::size_t>(channel) * 1000 % 255 >= 128);
  if (thousandths % 1000 == 0) return thousandths ? "1" : "0";
  char digits[] = {'0', '.', static_cast<char>('0' + thousandths / 100), static_cast<char>('0' + thousandths / 10 % 10),
                   static_cast<char>('0' + thousandths % 10)};
  std::size_t length = sizeof digits;
  while (digits[length - 1] == '0') --length;
  return std::string(digits, length);
}

// What the standard writes in place of the form `v`, with the value of `v`: {"value": 16, "unit": "px"}.
consteval std::string standard_form(token_type kind, json::value v) {
  if (kind == token_type::color) {
    const auto hex = v.string();
    const auto component = [&](std::size_t i) {
      return channel_text(hex.size() == 4 ? hex_digit(hex[1 + i]) * 17 : hex_digit(hex[1 + 2 * i]) * 16 + hex_digit(hex[2 + 2 * i]));
    };
    return join({"{\"colorSpace\": \"srgb\", \"components\": [", component(0), ", ", component(1), ", ", component(2),
                 "], \"hex\": \"", hex, "\"}"});
  }
  const std::string_view default_unit = kind == token_type::duration ? "ms" : "px";
  if (v.is(json::kind::number)) return join({"{\"value\": ", v.text(), ", \"unit\": \"", default_unit, "\"}"});
  const auto s = v.string();
  const auto n = json::detail::number_length(s);
  return join({"{\"value\": ", s.substr(0, n), ", \"unit\": \"", n < s.size() ? s.substr(n) : default_unit, "\"}"});
}

// `member` is empty for the value of a token, and the name of a part of a composite token otherwise.
consteval void fail_legacy(const token_scope& root, std::string_view member, token_type kind, json::value v) {
  token_fail(join({"'", token_path(root.root, v.text()), "'", member.empty() ? "" : " member '", member, member.empty() ? "" : "'",
                   " is written ", v.text(), ", a form from before the Design Tokens Format 2025.10. The standard writes it as ",
                   standard_form(kind, v), ". Run python3 tools/dtcg_fix.py on the token file, or set rules.tokens_legacy_values "
                   "in the settings while the files convert"}));
}

// The members of a composite token that hold a color, a dimension or a duration.
struct composite_part {
  token_type owner;
  std::string_view member;
  token_type kind;
};

consteval void check_part(const token_scope& root, std::string_view member, token_type kind, json::value v) {
  if (is_legacy_form(kind, v)) fail_legacy(root, member, kind, v);
}

consteval void check_parts(const token_scope& root, token_type owner, json::value v) {
  const std::initializer_list<composite_part> parts = {
      {token_type::border, "color", token_type::color}, {token_type::border, "width", token_type::dimension},
      {token_type::shadow, "color", token_type::color}, {token_type::shadow, "offsetX", token_type::dimension},
      {token_type::shadow, "offsetY", token_type::dimension}, {token_type::shadow, "blur", token_type::dimension},
      {token_type::shadow, "spread", token_type::dimension}, {token_type::typography, "fontSize", token_type::dimension},
      {token_type::typography, "letterSpacing", token_type::dimension},
      {token_type::transition, "duration", token_type::duration}, {token_type::transition, "delay", token_type::duration},
      {token_type::gradient, "color", token_type::color}};
  for (const composite_part& part : parts)
    if (part.owner == owner) check_part(root, part.member, part.kind, v[part.member]);
}

// A shadow may be a list of shadows and a gradient is a list of stops: each element is checked.
consteval void check_forms(const token_scope& root, token_type kind, json::value v) {
  if (v.is(json::kind::array)) {
    for (const json::value element : v.elements()) check_forms(root, kind, element);
  } else if (is_legacy_form(kind, v)) {
    fail_legacy(root, {}, kind, v);
  } else if (v.is(json::kind::object) && kind >= token_type::shadow && kind <= token_type::gradient) {
    check_parts(root, kind, v);
  }
}

// The strings of a vendor object, for the struct made by vendor_specs.
template <class G>
consteval G fill_vendor(json::value object) {
  G out{};
  auto walk = object.members().begin();
  template for (constexpr auto m : std::define_static_array(std::meta::nonstatic_data_members_of(
                    ^^G, std::meta::access_context::unchecked()))) {
    out.[:m:] = {kept_text(json::value{(*walk).text}.string()), from_design_tokens{}};
    ++walk;
  }
  return out;
}

consteval bool is_named(std::meta::info member, std::string_view name) {
  return std::meta::identifier_of(member) == name;
}

// The vendor data of a typography token, or of the token that its alias names.
consteval json::value font_words(const token_scope& root, json::value token) {
  const auto mine = vendor_object(token);
  const auto v = token["$value"];
  if (mine || !v.is(json::kind::string)) return mine;
  return font_words(root, find_token(root, v.string()).at);
}

// Reads which characters the font of a typography token holds.
consteval void put_font_words(const token_scope& root, json::value words, typography_token& out) {
  struct word {
    std::string_view key;
    std::string_view typography_token::*to;
  };
  for (const json::member m : words.members()) {
    const json::value said{m.text};
    if (!said.is(json::kind::string)) token_fail_in(root, m.text, {"'", m.key, "' of the font is not a string."});
    bool known = false;
    for (const word& w : {word{"characters", &typography_token::characters}, word{"extra_characters", &typography_token::extra_characters},
                          word{"icons", &typography_token::icons}})
      if (w.key == m.key) out.*w.to = kept_text(said.string()), known = true;
    if (!known)
      token_fail_in(root, m.text, {"a typography token has no '", m.key, "' in $extensions '", vendor_key,
                                   "'. It says which characters the font holds: \"characters\", \"extra_characters\" or \"icons\"."});
  }
}

// One token: its value is checked for a form from before the standard (unless the settings allow it) and read.
template <class M, bool Legacy>
consteval M fill_leaf(const token_scope& root, json::value token, const resolved_token& resolved) {
  if constexpr (!Legacy) check_forms(root, resolved.type, resolved.value);
  using value = typename token_payload<M>::type;
  if constexpr (std::same_as<value, typography_token>) {
    typography_token type = read_token(read_as<value>{}, root, resolved.value);
    put_font_words(root, font_words(root, token), type);
    return M{type, from_design_tokens{}};
  } else {
    return M{read_token(read_as<value>{}, root, resolved.value), from_design_tokens{}};
  }
}

// Fills the generated struct G from its group. Struct members and used JSON
// members are in the same order, so they are walked together; the members that
// hold vendor data and "$extends" come last and have no JSON member of their own.
template <class G, class Src, bool Legacy>
consteval G fill_tokens(json::value group, token_type inherited) {
  const token_scope& root = scope_of<Src>;
  if (auto t = group["$type"]) inherited = token_type_of(t.string());

  G out{};
  [[maybe_unused]] auto walk = group.members().begin();  // unused when the group has no members
  template for (constexpr auto m : std::define_static_array(std::meta::nonstatic_data_members_of(
                    ^^G, std::meta::access_context::unchecked()))) {
    using M = typename[:std::meta::type_of(m):];
    if constexpr (is_named(m, vendor_member)) {
      out.[:m:] = fill_vendor<M>(vendor_object(group));
    } else if constexpr (is_named(m, extends_member)) {
      out.[:m:] = {group["$extends"].is(json::kind::string) ? kept_text(group["$extends"].string()) : std::string_view{}};
    } else {
      while (!token_member_used(root, *walk, inherited)) ++walk;
      const json::member member = *walk;
      const json::value child{member.text};
      ++walk;
      if constexpr (is_token_leaf<M>) {
        out.[:m:] = fill_leaf<M, Legacy>(root, child, resolve_token(root, child, inherited));
      } else {
        out.[:m:] = fill_tokens<M, Src, Legacy>(child, inherited);
      }
    }
  }
  return out;
}

// Where the root object starts in the document: after any leading white space.
template <const auto& Doc>
inline constexpr std::size_t token_root_offset =
    static_cast<std::size_t>(token_root<Doc>().text().data() - token_text<Doc>().data());

// The documents of one reading: the file `Doc` and the files `Refs` it refers to.
template <const auto& Doc, const auto&... Refs>
struct token_sources {
  static_assert(sizeof...(Refs) <= most_token_references,
                "crui::tokens_over: a token file refers to at most four files. Name fewer, or merge two of them.");
  static constexpr std::size_t root_offset = token_root_offset<Doc>;
  static consteval std::string_view text() { return token_text<Doc>(); }
  // The name of the i-th file referred to, as the program spells its array: "day_document".
  static consteval std::string_view reference_name(std::size_t i) {
    const std::string_view names[] = {std::meta::display_string_of(std::meta::reflect_object(Refs))..., {}};
    return names[i];
  }
  static consteval token_scope scope() {
    if constexpr (sizeof...(Refs) == 0) {
      return token_scope{token_root<Doc>()};
    } else {
      return token_scope{token_root<Doc>(), {token_root<Refs>()...}, sizeof...(Refs)};
    }
  }
};

// A token of the file at a path that a file it refers to holds too, while the settings forbid it.
template <class Src>
consteval void check_not_shadowed(json::value group, const std::string& prefix) {
  const token_scope& scope = scope_of<Src>;
  for (const json::member m : group.members()) {
    const json::value child{m.text};
    if (m.key.starts_with("$") || !child.is(json::kind::object)) continue;
    const std::string path = prefix.empty() ? std::string(m.key) : prefix + "." + std::string(m.key);
    if (!child["$value"]) {
      check_not_shadowed<Src>(child, path);
      continue;
    }
    for (std::size_t i = 0; i < scope.ref_count; ++i)
      if (walk_path(scope.refs[i], path).at["$value"])
        token_fail("the token '" + path + "' is in this file and in " + str(Src::reference_name(i)) +
                   ", the file it refers to, and the settings forbid that (allow.shadowed_tokens is false). Rename "
                   "the token, or allow it: this file's token then wins for every alias");
  }
}

template <class Src, bool Legacy, bool Shadowing = true>
consteval auto load_tokens() {
  if constexpr (!Shadowing) check_not_shadowed<Src>(scope_of<Src>.root, {});
  return fill_tokens<token_group_t<Src, Src::root_offset, token_type::none>, Src, Legacy>(
      scope_of<Src>.root, token_type::none);
}

// The settings of a project, named through a template parameter so that they are read where a token
// file is, after the project's settings are known.
template <const auto& Doc>
struct settings_for {
  using type = override;
};

}  // namespace detail

namespace detail {
// A document embedded as an array of char: `constexpr char doc[] = { #embed ... , 0 };`
template <class T>
concept embedded_text = std::is_bounded_array_v<std::remove_cvref_t<T>> &&
                        std::same_as<std::remove_cv_t<std::remove_extent_t<std::remove_cvref_t<T>>>, char>;
}  // namespace detail

// The design tokens of the embedded DTCG document `Doc`, as a typed constant.
//
// A value in a form from before the Design Tokens Format 2025.10 ("#3366ff", "8px") is a compile error,
// unless the settings `O` set rules.tokens_legacy_values. tools/dtcg_fix.py rewrites a file.
template <const auto& Doc, class O = override>
  requires detail::embedded_text<decltype(Doc)>
inline constexpr auto tokens = detail::load_tokens<detail::token_sources<Doc>, detail::project<O>.rules.tokens_legacy_values>();

// The design tokens of the embedded document `Doc`, whose aliases may name the tokens of the files `Refs`:
//
//   constexpr auto day = crui::tokens_over<tokens_json, crui::signal::day_document>;   // "{color.surface}" is Signal's
//
// An alias is looked up in `Doc` first, then in each of `Refs` in order: a token of the file wins over one at the
// same path in a file it refers to (allow.shadowed_tokens = false in the settings makes that a compile error).
// The struct holds the groups of `Doc` only. An alias that no file holds is a compile error. The project's
// settings read the file, as crui::tokens with crui::override does; a resolver document beside the token file names
// the same files for design tools and tools/check_tokens.py (docs/tokens.md).
template <const auto& Doc, const auto&... Refs>
  requires detail::embedded_text<decltype(Doc)> && (detail::embedded_text<decltype(Refs)> && ...)
inline constexpr auto tokens_over = detail::load_tokens<
    detail::token_sources<Doc, Refs...>, detail::project<typename detail::settings_for<Doc>::type>.rules.tokens_legacy_values,
    detail::project<typename detail::settings_for<Doc>::type>.allow.shadowed_tokens>();

// ---- a resolver document --------------------------------------------------------------------------------------

// One token file of a program: the path a resolver document names it by, and its embedded array.
struct token_file_entry {
  std::string_view path;
  std::meta::info document;
};

// The embedded file `Doc`, named `Path` in a resolver document: crui::token_file<"tokens.json", tokens_json>.
template <detail::fixed Path, const auto& Doc>
  requires detail::embedded_text<decltype(Doc)>
inline constexpr token_file_entry token_file{Path.sv(), std::meta::reflect_object(Doc)};

// The token files a resolver document may name: crui::token_files{crui::token_file<...>, crui::signal::day_file}.
inline constexpr std::size_t most_token_files = 16;

struct token_files {
  std::array<token_file_entry, most_token_files> files{};
  std::size_t count = 0;

  template <std::same_as<token_file_entry>... E>
  consteval token_files(E... e) : files{e...}, count(sizeof...(E)) {  // NOLINT: implicit on purpose
    static_assert(sizeof...(E) <= most_token_files, "crui::token_files: at most 16 files.");
  }
};


}  // namespace crui
