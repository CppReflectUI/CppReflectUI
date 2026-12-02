// crui::resolved_tokens: the compiler reads a resolver document of the Design Tokens Format 2025.10 and the token
// files it names, which the program gives by the paths the resolver writes. docs/tokens.md shows this file; the
// rules of the reading are checked in tests/resolved_tokens_values.cpp, which the editor does not read.
#include <crui/resolver.hpp>
#include <crui/signal.hpp>
#include <crui/tokens.hpp>

#include <cstdio>

namespace {

//! [signal]
constexpr char tokens_json[] = {
#embed "signal_over.json"
    , 0};
constexpr char tokens_resolver_json[] = {
#embed "signal_over.resolver.json"
    , 0};

// The resolver names Signal's files as "cppreflectui/signal/day.json" and "cppreflectui/signal/dark.json".
constexpr crui::token_files signal_files{crui::token_file<"signal_over.json", tokens_json>, crui::signal::day_file,
                                       crui::signal::dark_file};

constexpr auto signal_day = crui::resolved_tokens<tokens_resolver_json, signal_files, {.mode = "day"}>;
constexpr auto signal_dark = crui::resolved_tokens<tokens_resolver_json, signal_files, {.mode = "dark"}>;
//! [signal]

}  // namespace

int main() {
  // The project's tile takes Signal's surface by day and by dark.
  const auto day = *signal_day.tile.bg_color, dark = *signal_dark.tile.bg_color;
  const bool differ = day.red != dark.red || day.green != dark.green || day.blue != dark.blue;
  std::printf(differ ? "ok\n" : "the two modes have one surface\n");
  return differ ? 0 : 1;
}
