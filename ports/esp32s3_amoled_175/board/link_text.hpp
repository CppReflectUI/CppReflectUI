// What a told link is: one that is fetched over TLS, or none.

#pragma once

#include <algorithm>
#include <optional>
#include <string_view>

namespace board {

inline constexpr std::string_view secure_scheme   = "https://";
inline constexpr std::string_view calendar_scheme = "webcal://";

// What follows the scheme of a link that can be fetched over TLS. A calendar program writes webcal:// for it. The
// link is a secret, so http:// is no way to send it, and one with a character that ends a request is refused.
constexpr std::optional<std::string_view> after_the_scheme(std::string_view link) {
  const std::string_view scheme = link.starts_with(calendar_scheme) ? calendar_scheme : secure_scheme;
  if (!link.starts_with(scheme) || link.size() == scheme.size()) return std::nullopt;
  const auto is_printed = [](char c) { return c > ' ' && c <= '~'; };
  if (!std::ranges::all_of(link, is_printed)) return std::nullopt;
  return link.substr(scheme.size());
}

}  // namespace board
