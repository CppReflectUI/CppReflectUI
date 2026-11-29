#pragma once

// Editor stub of lv/resolver.hpp: a resolver document of the Design Tokens Format 2025.10 read by the compiler.
//
//   constexpr auto day = lv::resolved_tokens<resolver_json, files, {.mode = "day"}>;
//
// tools/editor/generate.py writes a stub::resolver_file for each resolver document of the project: its inputs and
// the struct of its last file. The editor does not check the files of lv::token_files: GCC does.

#include <lv/detail/missing.hpp>
#include <lv/stub.hpp>
#include <lv/tokens.hpp>

namespace lv::detail {
template <>
inline constexpr bool included<"lv/resolver.hpp"> = true;

template <const auto& Resolver>
struct resolver_inputs_of<Resolver, true> {
  using type = typename stub::resolver_file<stub::token_key(Resolver)>::inputs;
};
}  // namespace lv::detail

namespace lv {

/// The design tokens that the resolver document `Resolver` gives for the contexts `In`, one for each modifier:
/// lv::resolved_tokens<resolver_json, files, {.mode = "day"}>. The struct is the one of the resolver's last file.
template <const auto& Resolver, const auto& Files, detail::resolver_inputs<Resolver> In>
  requires detail::resolver_arguments<decltype(Resolver), decltype(Files)> && detail::included<"lv/resolver.hpp">
inline constexpr typename stub::resolver_file<stub::token_key(Resolver)>::type resolved_tokens<Resolver, Files, In>{};

}  // namespace lv
