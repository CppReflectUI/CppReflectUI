#pragma once

/* How LVGL takes its heap from the program (CPPREFLECTUI_PROGRAM_HEAP). LVGL's allocator
 * includes this file and calls crui_lvgl_pool for its first pool; CppReflectUI's C++ code
 * includes it first and gives the memory before lv_init. */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The memory of LVGL's heap, of LV_MEM_SIZE bytes. Call it before lv_init. */
void crui_give_lvgl_heap(void* memory);

/* What LVGL's allocator asks for. It aborts when nothing was given. */
void* crui_lvgl_pool(size_t bytes);

#ifdef __cplusplus
}
#endif
