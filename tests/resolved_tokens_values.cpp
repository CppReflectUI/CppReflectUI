// crui::resolved_tokens: the compiler reads a resolver document of the Design Tokens Format 2025.10 and the token
// files it names, which the program gives by the paths the resolver writes. The result is the reading of
// crui::tokens_over that the resolver's order means: the last file over the files before it, a later file first.
// tests/resolved_tokens.cpp is the file docs/tokens.md shows; the editor does not read this one.
#include <crui/resolver.hpp>
#include <crui/signal.hpp>
#include <crui/tokens.hpp>

#include <cstdio>
#include <type_traits>

namespace {

constexpr char project_json[] = {
#embed "over_project.json"
    , 0};
constexpr char day_json[] = {
#embed "over_day.json"
    , 0};
constexpr char dark_json[] = {
#embed "over_dark.json"
    , 0};
constexpr char resolver_json[] = {
#embed "over_project.resolver.json"
    , 0};

// In this order a path that sorts before the one the resolver names comes first: only an equal path is the file.
constexpr crui::token_files files{crui::token_file<"over_dark.json", dark_json>, crui::token_file<"over_day.json", day_json>,
                                crui::token_file<"over_project.json", project_json>};

// The resolver's order is the mode's file, then the project: the project over the file of the mode.
constexpr auto day = crui::resolved_tokens<resolver_json, files, {.mode = "day"}>;
constexpr auto dark = crui::resolved_tokens<resolver_json, files, {.mode = "dark"}>;
constexpr auto by_default = crui::resolved_tokens<resolver_json, files>;  // the modifier's default, "day"

template <class A, class B>
constexpr bool same_type = std::is_same_v<std::remove_cvref_t<A>, std::remove_cvref_t<B>>;

static_assert(same_type<decltype(day), decltype(crui::tokens_over<project_json, day_json>)>);
static_assert(same_type<decltype(dark), decltype(crui::tokens_over<project_json, dark_json>)>);
static_assert(same_type<decltype(by_default), decltype(day)>);

// A set before a modifier, and the modifier before the project: the order is the files of each, in turn.
constexpr char set_first[] = R"({"version": "2025.10",
  "sets": {"first": {"sources": [{"$ref": "over_dark.json"}]}, "project": {"sources": [{"$ref": "over_project.json"}]}},
  "modifiers": {"mode": {"contexts": {"day": [{"$ref": "over_day.json"}]}, "default": "day"}},
  "resolutionOrder": [{"$ref": "#/sets/first"}, {"$ref": "#/modifiers/mode"}, {"$ref": "#/sets/project"}]})";
static_assert(same_type<decltype(crui::resolved_tokens<set_first, files>),
                        decltype(crui::tokens_over<project_json, day_json, dark_json>)>);

// Two modifiers, one of them written in resolutionOrder with a name, and a set written there too. Each input
// goes to its own modifier; "context" beside "contexts" is read as "contexts".
constexpr char two_modifiers[] = R"({"version": "2025.10",
  "modifiers": {"mode": {"context": "not read", "contexts": {"a": [{"$ref": "over_day.json"}], "b": [{"$ref": "over_dark.json"}]}}},
  "resolutionOrder": [
    {"name": "shade", "contexts": {"light": [{"$ref": "over_day.json"}], "deep": [{"$ref": "over_dark.json"}]}},
    {"$ref": "#/modifiers/mode"},
    {"sources": [{"$ref": "over_project.json"}]}]})";
static_assert(same_type<decltype(crui::resolved_tokens<two_modifiers, files, {.mode = "a", .shade = "deep"}>),
                        decltype(crui::tokens_over<project_json, day_json, dark_json>)>);
static_assert(same_type<decltype(crui::resolved_tokens<two_modifiers, files, {.mode = "b", .shade = "light"}>),
                        decltype(crui::tokens_over<project_json, dark_json, day_json>)>);

// The most files one reading holds: the project and four it refers to.
constexpr char five_files[] = R"({"version": "2025.10", "sets": {"all": {"sources": [
  {"$ref": "over_day.json"}, {"$ref": "over_dark.json"}, {"$ref": "over_day.json"}, {"$ref": "over_dark.json"},
  {"$ref": "over_project.json"}]}}, "resolutionOrder": [{"$ref": "#/sets/all"}]})";
static_assert(same_type<decltype(crui::resolved_tokens<five_files, files>),
                        decltype(crui::tokens_over<project_json, dark_json, day_json, dark_json, day_json>)>);

// The longest name of a context: 31 characters.
constexpr char long_name[] = R"({"version": "2025.10",
  "modifiers": {"mode": {"contexts": {"abcdefghijklmnopqrstuvwxyz01234": [{"$ref": "over_day.json"}]}}},
  "resolutionOrder": [{"$ref": "#/modifiers/mode"}, {"$ref": "#/sets/p"}], "sets": {"p": {"sources": [{"$ref": "over_project.json"}]}}})";
static_assert(same_type<decltype(crui::resolved_tokens<long_name, files, {.mode = "abcdefghijklmnopqrstuvwxyz01234"}>),
                        decltype(crui::tokens_over<project_json, day_json>)>);

constexpr bool same(lv_color_t a, lv_color_t b) { return a.red == b.red && a.green == b.green && a.blue == b.blue; }

// The project's own colour, and the colour an alias finds in the file of the mode.
static_assert(same(*day.tile.bg_color, *crui::tokens_over<project_json, day_json>.tile.bg_color));
static_assert(same(*dark.tile.bg_color, *crui::tokens_over<project_json, dark_json>.tile.bg_color));
static_assert(!same(*day.tile.bg_color, *dark.tile.bg_color));


}  // namespace

constexpr char tokens_json[] = {
#embed "signal_over.json"
    , 0};
constexpr char tokens_resolver_json[] = {
#embed "signal_over.resolver.json"
    , 0};
constexpr crui::token_files signal_files{crui::token_file<"signal_over.json", tokens_json>, crui::signal::day_file,
                                       crui::signal::dark_file};
constexpr auto signal_day = crui::resolved_tokens<tokens_resolver_json, signal_files, {.mode = "day"}>;
constexpr auto signal_dark = crui::resolved_tokens<tokens_resolver_json, signal_files, {.mode = "dark"}>;

// Signal's own colours, by day and by dark.
static_assert(same(*signal_day.tile.bg_color, *crui::signal::day_tokens.color.surface));
static_assert(same(*signal_dark.tile.bg_color, *crui::signal::dark_tokens.color.surface));
static_assert(!same(*signal_day.tile.bg_color, *signal_dark.tile.bg_color));

int main() {
  std::printf("ok\n");  // the checks are the static_asserts above: a resolver is read by the compiler
  return 0;
}
