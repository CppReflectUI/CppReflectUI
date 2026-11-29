// lv::resolved_tokens: the compiler reads a resolver document of the Design Tokens Format 2025.10 and the token
// files it names, which the program gives by the paths the resolver writes. The result is the reading of
// lv::tokens_over that the resolver's order means: the last file over the files before it, a later file first.
// tests/resolved_tokens.cpp is the file docs/tokens.md shows; the editor does not read this one.
#include <lv/resolver.hpp>
#include <lv/signal.hpp>
#include <lv/tokens.hpp>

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

constexpr lv::token_files files{lv::token_file<"over_project.json", project_json>,
                                lv::token_file<"over_day.json", day_json>, lv::token_file<"over_dark.json", dark_json>};

// The resolver's order is the mode's file, then the project: the project over the file of the mode.
constexpr auto day = lv::resolved_tokens<resolver_json, files, {.mode = "day"}>;
constexpr auto dark = lv::resolved_tokens<resolver_json, files, {.mode = "dark"}>;
constexpr auto by_default = lv::resolved_tokens<resolver_json, files>;  // the modifier's default, "day"

template <class A, class B>
constexpr bool same_type = std::is_same_v<std::remove_cvref_t<A>, std::remove_cvref_t<B>>;

static_assert(same_type<decltype(day), decltype(lv::tokens_over<project_json, day_json>)>);
static_assert(same_type<decltype(dark), decltype(lv::tokens_over<project_json, dark_json>)>);
static_assert(same_type<decltype(by_default), decltype(day)>);

constexpr bool same(lv_color_t a, lv_color_t b) { return a.red == b.red && a.green == b.green && a.blue == b.blue; }

// The project's own colour, and the colour an alias finds in the file of the mode.
static_assert(same(*day.tile.bg_color, *lv::tokens_over<project_json, day_json>.tile.bg_color));
static_assert(same(*dark.tile.bg_color, *lv::tokens_over<project_json, dark_json>.tile.bg_color));
static_assert(!same(*day.tile.bg_color, *dark.tile.bg_color));


}  // namespace

constexpr char tokens_json[] = {
#embed "signal_over.json"
    , 0};
constexpr char tokens_resolver_json[] = {
#embed "signal_over.resolver.json"
    , 0};
constexpr lv::token_files signal_files{lv::token_file<"signal_over.json", tokens_json>, lv::signal::day_file,
                                       lv::signal::dark_file};
constexpr auto signal_day = lv::resolved_tokens<tokens_resolver_json, signal_files, {.mode = "day"}>;
constexpr auto signal_dark = lv::resolved_tokens<tokens_resolver_json, signal_files, {.mode = "dark"}>;

// Signal's own colours, by day and by dark.
static_assert(same(*signal_day.tile.bg_color, *lv::signal::day_tokens.color.surface));
static_assert(same(*signal_dark.tile.bg_color, *lv::signal::dark_tokens.color.surface));
static_assert(!same(*signal_day.tile.bg_color, *signal_dark.tile.bg_color));

int main() {
  std::printf("ok\n");  // the checks are the static_asserts above: a resolver is read by the compiler
  return 0;
}
