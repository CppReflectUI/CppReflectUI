// LVGL's allocator when CPPREFLECTUI_PAGE_MEMORY is on (include/crui/detail/page_memory.hpp).
//
// Two kinds of memory. A page's block belongs to a slot of crui::shown: while the page is built,
// what LVGL allocates is cut from the block, and what is freed of it becomes a hole of the block
// for a later allocation that fits, merged with its neighbours. Everything
// else comes from the shared pool, LVGL's own TLSF over an array of LV_MEM_SIZE bytes, as LVGL's
// built-in allocator would serve it.
//
// One machine word before each allocation of a block says its size and which block it came from. An
// allocation of the shared pool has no such word, so the pool counts as LVGL's own allocator counts:
// an address that lies in no block belongs to the pool.

#include <crui/detail/page_memory.hpp>

#include <lvgl/lvgl.h>
#include <src/stdlib/builtin/lv_tlsf.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {

constexpr std::size_t word = sizeof(void*);
constexpr std::size_t most_open = 8;      // blocks open at once: pages built inside pages
constexpr std::size_t most_blocks = 32;   // blocks known at once: the slots of every crui::shown
constexpr std::size_t most_pools = 4;     // pools added with lv_mem_add_pool, PSRAM on a board

struct alignas(void*) header {
  std::uint32_t size : 24;   // of the payload, a whole number of words
  std::uint32_t block : 7;   // the index of its block
  std::uint32_t spare : 1;
};
static_assert(sizeof(header) == word);

constexpr std::size_t rounded(std::size_t n) { return n < word ? word : (n + word - 1) / word * word; }
struct block {
  std::byte* base = nullptr;
  std::size_t size = 0;
  std::size_t top = 0;      // what was cut from the block so far
  std::size_t peak = 0;     // the furthest `top` went: what the block must hold
  std::size_t spilled = 0;
  std::size_t live = 0;
  void* free_with = nullptr;  // given back to the shared pool when the last abandoned block with it is empty
  bool abandoned = false;     // its page ended without deleting its widgets; LVGL deletes them next
  header* holes = nullptr;  // freed and not yet used again, in address order, no two of them neighbours
};

constinit block blocks[most_blocks]{};
constinit std::uint32_t open_stack[most_open]{};
constinit std::size_t open_count = 0;

constinit std::size_t unblocked = 0;  // pages built in the shared pool because their block could not open
constinit lv_tlsf_t pool = nullptr;
constinit lv_pool_t added_pools[most_pools]{};
constinit std::size_t pool_used = 0;
constinit std::size_t pool_peak = 0;
alignas(std::max_align_t) LV_ATTRIBUTE_LARGE_RAM_ARRAY constinit std::byte pool_memory[LV_MEM_SIZE]{};

header* header_of(void* p) { return static_cast<header*>(p) - 1; }

void count_use(block& b) {
  if (b.top > b.peak) b.peak = b.top;
}

// A hole keeps the next hole where its payload was.
header*& next_hole(header* h) { return *reinterpret_cast<header**>(h + 1); }

std::byte* end_of(header* h) { return reinterpret_cast<std::byte*>(h + 1) + h->size; }

// The room of hole `h` above `payload` bytes becomes a hole of its own, when one fits there.
void split(header* h, std::size_t payload) {
  if (h->size < payload + sizeof(header) + word) return;
  auto* rest = reinterpret_cast<header*>(reinterpret_cast<std::byte*>(h + 1) + payload);
  *rest = {.size = static_cast<std::uint32_t>(h->size - payload - sizeof(header)), .block = h->block, .spare = 0};
  next_hole(rest) = next_hole(h);
  next_hole(h) = rest;
  h->size = static_cast<std::uint32_t>(payload);
}

// The first hole that holds `payload` bytes, or null.
void* from_holes(block& b, std::size_t payload) {
  for (header** link = &b.holes; *link != nullptr; link = &next_hole(*link)) {
    header* h = *link;
    if (h->size < payload) continue;
    split(h, payload);
    *link = next_hole(h);
    return h + 1;
  }
  return nullptr;
}

// Hole `h` takes the hole right after it into itself.
void merge_next(header* h) {
  header* next = next_hole(h);
  if (next == nullptr || end_of(h) != reinterpret_cast<std::byte*>(next)) return;
  h->size = static_cast<std::uint32_t>(h->size + sizeof(header) + next->size);
  next_hole(h) = next_hole(next);
}

// Makes a hole of `h`, merged with its neighbours. A hole at the top of the block is room again.
void add_hole(block& b, header* h) {
  header** link = &b.holes;
  header** link_before = nullptr;
  while (*link != nullptr && *link < h) {
    link_before = link;
    link = &next_hole(*link);
  }
  next_hole(h) = *link;
  *link = h;
  merge_next(h);
  if (link_before != nullptr) {
    header* before = *link_before;
    merge_next(before);
    if (next_hole(before) != h) {
      h = before;
      link = link_before;
    }
  }
  if (end_of(h) != b.base + b.top) return;
  b.top = static_cast<std::size_t>(reinterpret_cast<std::byte*>(h) - b.base);
  *link = nullptr;
}

void* from_pool(std::size_t size) {
  void* p = lv_tlsf_malloc(pool, size);
  if (p == nullptr) return nullptr;
  pool_used += lv_tlsf_block_size(p);
  if (pool_used > pool_peak) pool_peak = pool_used;
  return p;
}

void to_pool(void* p) {
  pool_used -= lv_tlsf_block_size(p);
  lv_tlsf_free(pool, p);
}

void* from_block(std::uint32_t index, std::size_t size) {
  block& b = blocks[index];
  const std::size_t payload = rounded(size);
  void* p = from_holes(b, payload);
  if (p == nullptr) {
    if (b.top + sizeof(header) + payload > b.size) {
      b.spilled += sizeof(header) + payload;
      return from_pool(size);
    }
    auto* h = reinterpret_cast<header*>(b.base + b.top);
    *h = {.size = static_cast<std::uint32_t>(payload), .block = index, .spare = 0};
    b.top += sizeof(header) + payload;
    p = h + 1;
  }
  ++b.live;
  count_use(b);
  return p;
}

// An abandoned block is gone once it is empty, and the memory it shares with others once all of them are.
void forget(block& b) {
  void* with = b.free_with;
  b = {};
  if (with == nullptr) return;
  for (const block& other : blocks)
    if (other.base != nullptr && other.free_with == with) return;
  lv_free(with);
}

// The header is read only while the block is not abandoned: an abandoned block's memory may be reused.
void to_block(block& b, header* h) {
  --b.live;
  if (b.abandoned) {  // its memory is no longer kept in order: only the count matters
    if (b.live == 0) forget(b);
    return;
  }
  add_hole(b, h);
}

// The block that `p` was cut from, or null for the shared pool: the blocks are few, and an address is
// compared with each.
block* block_of(const void* p) {
  const auto* at = static_cast<const std::byte*>(p);
  for (block& b : blocks)
    if (b.base != nullptr && at >= b.base && at < b.base + b.size) return &b;
  return nullptr;
}

// The block open now, or null.
block* open_block() {
  if (open_count == 0 || crui::detail::outside_pages != 0) return nullptr;
  return &blocks[open_stack[open_count - 1]];
}

block* block_at(const void* memory) {
  for (block& b : blocks)
    if (b.base != nullptr && b.base == memory) return &b;
  return nullptr;
}

// An allocation grows where it stands: into the block's room above it, or into a hole right after it.
bool grow_in_place(block& b, header* h, std::size_t payload) {
  const std::size_t more = payload - h->size;
  if (end_of(h) == b.base + b.top) {
    if (b.top + more > b.size) return false;
    b.top += more;
    h->size = static_cast<std::uint32_t>(payload);
    count_use(b);
    return true;
  }
  for (header** link = &b.holes; *link != nullptr; link = &next_hole(*link)) {
    header* hole = *link;
    if (reinterpret_cast<std::byte*>(hole) != end_of(h)) continue;
    const std::size_t room = sizeof(header) + hole->size;
    if (room < more) return false;
    if (room - more >= sizeof(header) + word) {  // the rest of the hole stays one
      auto* rest = reinterpret_cast<header*>(reinterpret_cast<std::byte*>(hole) + more);
      header* after = next_hole(hole);
      *rest = {.size = static_cast<std::uint32_t>(room - more - sizeof(header)), .block = h->block, .spare = 0};
      next_hole(rest) = after;
      *link = rest;
      h->size = static_cast<std::uint32_t>(payload);
    } else {
      *link = next_hole(hole);
      h->size = static_cast<std::uint32_t>(h->size + room);
    }
    return true;
  }
  return false;
}

// As LVGL's own allocator: a shrink gives the rest back, a growth may stay in place.
void* resize_in_pool(void* p, std::size_t new_size) {
  pool_used -= lv_tlsf_block_size(p);
  void* moved = lv_tlsf_realloc(pool, p, new_size);
  pool_used += lv_tlsf_block_size(moved != nullptr ? moved : p);
  if (pool_used > pool_peak) pool_peak = pool_used;
  return moved;
}

// The bytes of an allocation of a block that may be copied. An abandoned block's headers are not read.
std::size_t bytes_of(const block& home, void* p) {
  if (home.abandoned) return static_cast<std::size_t>(home.base + home.size - static_cast<std::byte*>(p));
  return header_of(p)->size;
}

bool stays(block& home, void* p, std::size_t new_size) {
  header* h = header_of(p);
  const std::size_t payload = rounded(new_size);
  return payload <= h->size || grow_in_place(home, h, payload);
}

// An allocation of a block stays in it only while its page is built, so that a block is as large as the
// build's peak, which the compiler adds up; what grows afterwards (a text set later) goes to the pool.
void* resize_in_block(block& home, void* p, std::size_t new_size) {
  const std::size_t has = bytes_of(home, p);
  const bool building = open_block() == &home;
  if (building && stays(home, p, new_size)) return p;
  void* q = building ? from_block(open_stack[open_count - 1], new_size) : from_pool(new_size);
  if (q == nullptr) return nullptr;
  std::memcpy(q, p, has < new_size ? has : new_size);
  lv_free_core(p);
  return q;
}

void walk(void*, std::size_t size, int used, void* user) {
  auto* m = static_cast<lv_mem_monitor_t*>(user);
  m->total_size += size;
  if (used != 0) {
    ++m->used_cnt;
    return;
  }
  ++m->free_cnt;
  m->free_size += size;
  if (size > m->free_biggest_size) m->free_biggest_size = size;
}

}  // namespace

namespace crui::detail {

// The slot's next page may be larger or smaller than the last one: the block takes its size and starts its
// count again. What LVGL still holds of the page before (live allocations among the holes) stays where it is.
void reopen(block& b, std::size_t bytes) {
  b.size = bytes < b.top ? b.top : bytes;
  b.peak = b.top;
  b.spilled = 0;
}

block* new_block(void* memory, std::size_t bytes) {
  for (block& free : blocks)
    if (free.base == nullptr) {
      free = {.base = static_cast<std::byte*>(memory), .size = bytes};
      return &free;
    }
  return nullptr;
}

bool open_page_block(void* memory, std::size_t bytes) {
  block* b = block_at(memory);
  // Full, or LVGL has not freed all of the block's last page yet: the page is built in the shared pool.
  if (open_count == most_open || (b != nullptr && b->abandoned)) {
    ++unblocked;
    return false;
  }
  if (b == nullptr)
    b = new_block(memory, bytes);
  else
    reopen(*b, bytes);
  if (b == nullptr) {
    ++unblocked;
    return false;
  }
  open_stack[open_count++] = static_cast<std::uint32_t>(b - blocks);
  return true;
}

std::size_t pages_built_outside_blocks() { return unblocked; }

void close_page_block() {
  if (open_count > 0) --open_count;
}

page_block_use page_block_use_of(const void* memory) {
  const block* b = block_at(memory);
  if (b == nullptr) return {};
  return {.peak = b->peak, .spilled = b->spilled, .live = b->live};
}

std::size_t page_blocks(page_block_report* out, std::size_t room) {
  std::size_t n = 0;
  for (const block& b : blocks)
    if (b.base != nullptr && n < room)
      out[n++] = {.memory = b.base,
                  .size = b.size,
                  .use = {.peak = b.peak, .spilled = b.spilled, .live = b.live},
                  .abandoned = b.abandoned};
  return n;
}

void abandon_page_block(const void* memory, void* free_with) {
  block* b = block_at(memory);
  if (b == nullptr) {
    if (free_with != nullptr) lv_free(free_with);
    return;
  }
  b->free_with = free_with;
  b->abandoned = true;
  if (b->live == 0) forget(*b);
}

}  // namespace crui::detail

extern "C" {

void lv_mem_init(void) {
  pool = lv_tlsf_create_with_pool(pool_memory, sizeof pool_memory);
  pool_used = 0;
  pool_peak = 0;
  for (block& b : blocks) b = {};
  for (lv_pool_t& added : added_pools) added = nullptr;
  open_count = 0;
  unblocked = 0;
}

// The pool stays readable after LVGL ends, as with LVGL's own allocator: an object that ends after
// lv_deinit (a static of the program) may still free what it holds.
void lv_mem_deinit(void) { lv_tlsf_destroy(pool); }

lv_mem_pool_t lv_mem_add_pool(void* mem, size_t bytes) {
  lv_pool_t added = lv_tlsf_add_pool(pool, mem, bytes);
  for (lv_pool_t& slot : added_pools)
    if (added != nullptr && slot == nullptr) {
      slot = added;
      break;
    }
  return added;
}

void lv_mem_remove_pool(lv_mem_pool_t p) {
  for (lv_pool_t& slot : added_pools)
    if (slot == p) slot = nullptr;
  lv_tlsf_remove_pool(pool, p);
}

void* lv_malloc_core(size_t size) {
  if (open_block() != nullptr) return from_block(open_stack[open_count - 1], size);
  return from_pool(size);
}

void lv_free_core(void* p) {
  if (block* b = block_of(p); b != nullptr)
    to_block(*b, header_of(p));
  else
    to_pool(p);
}

void* lv_realloc_core(void* p, size_t new_size) {
  if (p == nullptr) return lv_malloc_core(new_size);
  if (block* home = block_of(p); home != nullptr) return resize_in_block(*home, p, new_size);
  return resize_in_pool(p, new_size);
}

void lv_mem_monitor_core(lv_mem_monitor_t* m) {
  *m = {};
  lv_tlsf_walk_pool(lv_tlsf_get_pool(pool), &walk, m);
  for (lv_pool_t added : added_pools)
    if (added != nullptr) lv_tlsf_walk_pool(added, &walk, m);
  m->used_pct = static_cast<std::uint8_t>(100 - 100 * m->free_size / m->total_size);
  m->frag_pct = m->free_size == 0 ? 0 : static_cast<std::uint8_t>(100 - m->free_biggest_size * 100 / m->free_size);
  m->max_used = pool_peak;
}

lv_result_t lv_mem_test_core(void) { return lv_tlsf_check(pool) == 0 ? LV_RESULT_OK : LV_RESULT_INVALID; }

}  // extern "C"
