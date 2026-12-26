# Page memory

With page memory, each page of `crui::shown` is built in a block of memory of its own, and the block goes back with the page as a whole. Pages that come and go then leave no holes in LVGL's heap. The compiler works out each block's size from the page's tree. No screen changes: it is an option of the build.

It is off by default. Turn it on where the heap is small enough for the holes to matter, such as a microcontroller with many pages.

## Turn it on

```sh
cmake -S . -B build -DCPPREFLECTUI_PAGE_MEMORY=ON
```

The option puts CppReflectUI's allocator in the place of LVGL's. Everything that is not part of a page comes from one shared pool of `CPPREFLECTUI_LVGL_HEAP_BYTES`, as before, and `lv_mem_add_pool` adds to that pool.

## What is in a page's block

- What LVGL allocates while the page is built: its widgets, their styles and handlers, and their texts.
- Not the rows of `crui::each` or `crui::each_visible`: their number comes from the data.
- Not what the page allocates later, such as a longer text set by a state.
- Not the LVGL subject of a `crui::state`, which lives as long as the state.

All of that is in the shared pool.

## The size of a block

The compiler adds up, for each widget, the size of LVGL's struct, an allowance for the widget, one for each property set, one for each style of a part or a state, and the texts. A text that follows a state counts as one of 31 characters. A page that needs more than its block is not an error: what does not fit comes from the shared pool.

A slot of `crui::shown` holds its page and the page's block, so the node needs as many blocks as `.alive`. With pages of other files (`crui::page`), each slot is one allocation of the shared pool, made when the tree is mounted.

With `.alive = 1` and no transition, the new page is built in the block of the page it replaces, also when LVGL still holds a piece of the old one: LVGL frees some things late (the display's event for a label that has not been laid out yet, until the event that is being sent ends). Such a piece stays in the block among its free parts, and the new page is built around it. The block has room for that as long as it was sized with its allowance: only a page that does not fit takes the rest from the shared pool.

## LVGL's version

The sizes of LVGL's structs are read by the build from LVGL's private header, with the target's compiler and LVGL settings, for a list of widgets kept for each LVGL version. No file of the program reads that header. With another LVGL ref the configure step stops with a message that says which list to check.

## Limits

- The allowances are fitted on a 64-bit host and counted in pointers and bytes. On a 32-bit board they were measured once, by hand: the 22 screens of the watch on the ESP32-S3 used 78 to 96 percent of their blocks and none spilled (2026-12-26). No test of the repository runs on a 32-bit target yet. The watch on that board is built with page memory.
- The allocator takes no lock: use it with `LV_USE_OS` off, LVGL's default.
- `LV_MEM_ADR` and `LV_MEM_POOL_ALLOC` have no effect with page memory.
- `CPPREFLECTUI_PROGRAM_HEAP` cannot be on with it: each puts its own allocator in LVGL's place, and the configure step stops with a message.
