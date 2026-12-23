#pragma once

// What the check of a tree's text says, for the tests of it.

#include <crui/crui.hpp>

#include <cstddef>
#include <string_view>

template <const auto& Tree>
constexpr std::string_view told = crui::detail::contrast::unreadable<Tree>;

// True when the message of the tree names `part`. Not std::string_view::contains: under a sanitizer GCC 16.2 does not
// compare the address of a stored text in constant evaluation.
template <const auto& Tree>
consteval bool tells(std::string_view part) {
  const std::string_view all = told<Tree>;
  for (std::size_t from = 0; from + part.size() <= all.size(); ++from) {
    std::size_t same = 0;
    while (same < part.size() && all[from + same] == part[same]) ++same;
    if (same == part.size()) return true;
  }
  return false;
}
