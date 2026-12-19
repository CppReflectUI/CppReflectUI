#pragma once
// The header of numbers that the build writes specializes these; the editor needs their declarations only.

#include <crui/config.hpp>

#include <cstddef>

namespace crui::detail {

struct widget_size {
  const char* name;
  std::size_t bytes;
};
template <class = override>
extern const widget_size widget_sizes[];
template <class = override>
extern const std::size_t spec_attr_size;

}  // namespace crui::detail
