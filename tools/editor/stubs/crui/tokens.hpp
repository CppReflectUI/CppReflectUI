#pragma once

// Editor stub of crui/tokens.hpp: design tokens from a W3C Design Tokens (DTCG) file.
//
//   constexpr char tokens_json[] = {
//   #embed "tokens.json"
//       , 0};
//   constexpr auto tok = crui::tokens<tokens_json>;
//
// The struct of each token file of the project is in crui/token_files.hpp, under a key.
// The editor embeds a marker file in place of the token file (see overlay.yaml next to
// the stubs): it holds the key. Without the marker the key is worked out from the bytes.

#include <crui/config.hpp>
#include <crui/detail/fixed_string.hpp>
#include <crui/token_files.hpp>
#include <crui/token_types.hpp>
#include <crui/values.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace crui {

namespace stub {

inline constexpr std::string_view token_mark = "@cppreflectui-editor-tokens:";

// The number after the mark.
constexpr std::uint64_t marked_key(std::string_view text) {
  std::uint64_t key = 0;
  for (char c : text.substr(token_mark.size())) {
    if (c < '0' || c > '9') break;
    key = key * 10 + static_cast<std::uint64_t>(c - '0');
  }
  return key;
}

constexpr std::uint64_t fnv(std::uint64_t key, std::uint64_t byte) {
  return (key ^ (byte & 0xff)) * 0x100000001b3ULL;
}

// The same number as key_of in tools/editor/token_stubs.py: FNV-1a over the size and every
// byte, the zeros at the end left out. The editor embeds a marker in place of a token file, so
// this runs on a file that the editor did not replace only.
constexpr std::uint64_t key_of_bytes(std::string_view text) {
  while (!text.empty() && text.back() == '\0') text.remove_suffix(1);
  std::uint64_t key = 0xcbf29ce484222325ULL;
  for (int i = 0; i < 8; ++i) key = fnv(key, static_cast<std::uint64_t>(text.size()) >> (8 * i));
  for (const char c : text) key = fnv(key, static_cast<unsigned char>(c));
  return key;
}

template <std::size_t N>
constexpr std::uint64_t token_key(const char (&doc)[N]) {
  const std::string_view text{doc, N};
  return text.starts_with(token_mark) ? marked_key(text) : key_of_bytes(text);
}

}  // namespace stub

namespace detail {
/// A document embedded as an array of char: `constexpr char doc[] = { #embed ... , 0 };`
template <class T>
concept embedded_text = std::is_bounded_array_v<std::remove_cvref_t<T>> &&
                        std::same_as<std::remove_cv_t<std::remove_extent_t<std::remove_cvref_t<T>>>, char>;
}  // namespace detail

/// The design tokens of the embedded DTCG document `Doc`, as a typed constant: a
/// struct for each group, an crui::token<T> for each token. A value in a form from before the Design Tokens
/// Format 2025.10 ("#3366ff", "8px") is an error in a build, unless the settings `O` allow it.
/// The editor does not read the setting.
template <const auto& Doc, class O = override>
  requires detail::embedded_text<decltype(Doc)>
inline constexpr typename stub::token_file<stub::token_key(Doc)>::type tokens{};

/// The design tokens of the embedded document `Doc`, whose aliases may name the tokens of the files `Refs`:
/// crui::tokens_over<tokens_json, crui::signal::day_document>. An alias is looked up in `Doc` first, then in each of
/// `Refs` in order; the struct holds the groups of `Doc` only. The editor finds the files through the resolver
/// document beside the token file.
template <const auto& Doc, const auto&... Refs>
  requires detail::embedded_text<decltype(Doc)> && (detail::embedded_text<decltype(Refs)> && ...)
inline constexpr typename stub::token_file<stub::token_key(Doc)>::type tokens_over{};

/// One token file of a program: the path a resolver document names it by, and its embedded array.
struct token_file_entry {
  const char* path;
  const void* document;
};

/// The embedded file `Doc`, named `Path` in a resolver document: crui::token_file<"tokens.json", tokens_json>.
template <detail::fixed Path, const auto& Doc>
  requires detail::embedded_text<decltype(Doc)>
inline constexpr token_file_entry token_file{Path.s, &Doc};

/// The most files crui::token_files holds.
inline constexpr std::size_t most_token_files = 16;

/// The token files a resolver document may name: crui::token_files{crui::token_file<...>, crui::signal::day_file}.
struct token_files {
  template <std::same_as<token_file_entry>... E>
  constexpr token_files(E...) {}  // NOLINT: implicit on purpose
};

}  // namespace crui
