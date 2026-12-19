#pragma once
// The size of LVGL's struct of each widget, which the block of a page is summed from. With CPPREFLECTUI_PAGE_MEMORY the
// build writes them into a header of numbers that every file reads (lib/page_memory/page_sizes_probe.hpp).

#include <crui/config.hpp>

#include <cstddef>
#include <string_view>

namespace crui::detail {

struct widget_size {
  std::string_view name;
  std::size_t bytes;
};

}  // namespace crui::detail
