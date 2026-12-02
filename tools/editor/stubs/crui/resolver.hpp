#pragma once

// Editor stub of crui/resolver.hpp: a resolver document of the Design Tokens Format 2025.10 read by the compiler.
//
//   constexpr auto day = crui::resolved_tokens<resolver_json, files, {.mode = "day"}>;
//
// tools/editor/generate.py writes a stub::resolver_file for each resolver document of the project: its inputs and
// the struct of its last file. The editor does not check the files of crui::token_files: GCC does.

#include <crui/detail/missing.hpp>
#include <crui/stub.hpp>
#include <crui/tokens.hpp>

namespace crui::detail {
template <>
inline constexpr bool included<"crui/resolver.hpp"> = true;

template <const auto& Resolver>
struct resolver_inputs_of<Resolver, true> {
  using type = typename stub::resolver_file<stub::token_key(Resolver)>::inputs;
};
}  // namespace crui::detail

namespace crui {

/// The design tokens that the resolver document `Resolver` gives for the contexts `In`, one for each modifier:
/// crui::resolved_tokens<resolver_json, files, {.mode = "day"}>. The struct is the one of the resolver's last file.
template <const auto& Resolver, const auto& Files, detail::resolver_inputs<Resolver> In>
  requires detail::resolver_arguments<decltype(Resolver), decltype(Files)> && detail::included<"crui/resolver.hpp">
inline constexpr typename stub::resolver_file<stub::token_key(Resolver)>::type resolved_tokens<Resolver, Files, In>{};

}  // namespace crui
