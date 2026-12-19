#pragma once
// What the tests ask of the page allocator. Templates, so that a build without CPPREFLECTUI_PAGE_MEMORY,
// which has no allocator to link, names none of its functions.

#include <crui/detail/page_memory.hpp>

#include <array>
#include <cstddef>

struct page_memory_use {
  std::size_t blocks = 0;     // blocks known now
  std::size_t used = 0;       // blocks that a page has allocated in
  std::size_t spilled = 0;    // bytes that did not fit their block
  std::size_t abandoned = 0;  // blocks of ended pages that LVGL still holds some of
  std::size_t outside = 0;    // pages built in the shared pool
};

template <bool On = crui::detail::built_with<>.page_memory>
page_memory_use page_memory_now() {
  page_memory_use total;
  if constexpr (On) {
    std::array<crui::detail::page_block_report, 16> blocks{};
    total.blocks = crui::detail::page_blocks(blocks.data(), blocks.size());
    for (std::size_t i = 0; i < total.blocks; ++i) {
      total.used += blocks[i].use.peak > 0;
      total.spilled += blocks[i].use.spilled;
      total.abandoned += blocks[i].abandoned;
    }
    total.outside = crui::detail::pages_built_outside_blocks();
  }
  return total;
}
