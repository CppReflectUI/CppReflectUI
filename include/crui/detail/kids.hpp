#pragma once

// The struct that holds the children of a node: what crui/tree.hpp builds and what the check of crui/detail/contrast.hpp
// walks.

#include <crui/props.hpp>

#include <cstddef>
#include <meta>

namespace crui {

namespace detail {

// Whether T is a crui::node; crui/tree.hpp, which declares it, says which are.
template <class T>
inline constexpr bool is_node = false;

// T, but only where the template around it is used: a std::vector<T> written plainly is made in every file.
template <class, class T>
struct when_used {
  using type = T;
};

template <class... Kids>
struct kids_of {
  struct type;
  consteval { std::meta::define_aggregate(^^type, numbered_members('k', {^^Kids...})); }
};

// The children of a node: a struct with the members k0, k1, ..., one for each child.
// Reflection makes it, so that all children are written into it in one step. A list
// built child by child copied the children after each one again, and the compiler
// walks every member of a node it copies.
template <class... Kids>
using kids = typename kids_of<Kids...>::type;

template <class List>
inline constexpr auto kid_members = std::define_static_array(
    std::meta::nonstatic_data_members_of(^^List, std::meta::access_context::unchecked()));

template <std::size_t I, class List>
constexpr const auto& kid(const List& l) {
  return l.[:kid_members<List>[I]:];
}

}  // namespace detail

}  // namespace crui
