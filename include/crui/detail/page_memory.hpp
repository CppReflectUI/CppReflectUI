#pragma once
// Page memory: what LVGL allocates while a page of crui::shown is built comes from a block that
// the page's slot holds, and goes back with the page as a whole, so pages that come and go leave
// no pieces in LVGL's heap. The allocator is lib/page_memory/page_memory.cpp, built into LVGL
// when CPPREFLECTUI_PAGE_MEMORY is on; everything else LVGL allocates comes from one shared pool
// of a fixed size (CPPREFLECTUI_LVGL_HEAP_BYTES).
//
// The core reads `outside_pages_while` of this header, which is empty when the option is off.

#include <crui/config.hpp>

#include <cstddef>

namespace crui::detail {

// While it is above zero, what LVGL allocates comes from the shared pool even while a page is
// built: an object that outlives the page (the LVGL subject of a crui::state) is made under it.
inline constinit int outside_pages = 0;

// While it lives, LVGL allocates from the shared pool: for what outlives the page that is being
// built (a state's LVGL subject), and for what the compiler cannot count (the rows of crui::each,
// whose number comes from the data). Nothing when CPPREFLECTUI_PAGE_MEMORY is off.
struct outside_pages_while {
  outside_pages_while() {
    if constexpr (built_with<>.page_memory) ++outside_pages;
  }
  ~outside_pages_while() {
    if constexpr (built_with<>.page_memory) --outside_pages;
  }
  outside_pages_while(const outside_pages_while&) = delete;
  outside_pages_while& operator=(const outside_pages_while&) = delete;
};

// Opens a page's block over `bytes` bytes at `memory`, which the caller owns and keeps until
// `release_page_block`. Blocks nest: the block opened last takes the allocations until it is
// closed. False when no more blocks can be open at once.
bool open_page_block(void* memory, std::size_t bytes);

// Closes the block opened last; it keeps what was allocated in it.
void close_page_block();

// What a block holds and held, for the tests and the board's report.
struct page_block_use {
  std::size_t peak;     // the most bytes of the block that were needed, its headers and holes included
  std::size_t spilled;  // bytes that did not fit and came from the shared pool instead
  std::size_t live;     // allocations of the block not freed yet
};

// The use of the block at `memory`; all zero when no block is there.
page_block_use page_block_use_of(const void* memory);

// Every block known now, with its size, for a test that checks the compiler's sizes.
struct page_block_report {
  const void* memory;
  std::size_t size;
  page_block_use use;
  bool abandoned;  // its page ended and LVGL still holds some of it
};
std::size_t page_blocks(page_block_report* out, std::size_t room);

// How many pages were built in the shared pool because their block could not be opened: its last
// page not yet freed by LVGL, or too many blocks at once.
std::size_t pages_built_outside_blocks();

// Leaves the block at `memory` to the widgets of its page, which LVGL deletes after the node that held
// it ended: their frees only count down, and when the last of the blocks left with the same `free_with`
// is empty, `free_with` goes back to the shared pool (null: nothing to give back). A block that is
// already empty goes at once.
void abandon_page_block(const void* memory, void* free_with);

// Gives the block at `memory` back after its page ended. LVGL may still free some of the page's
// memory later (what the display keeps of a label until the first layout): the block is then not
// opened again until the last of it is freed, and a page built meanwhile takes the shared pool.
void release_page_block(const void* memory);

// The bytes that a page's block needs for allocations of `payload` bytes each, headers and
// rounding included: the compiler's sum of a page is made of these.
consteval std::size_t page_block_bytes(std::size_t payload) {
  constexpr std::size_t word = sizeof(void*);
  const std::size_t rounded = payload < word ? word : (payload + word - 1) / word * word;
  return word + rounded;
}

}  // namespace crui::detail
