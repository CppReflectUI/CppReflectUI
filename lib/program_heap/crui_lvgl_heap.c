#include "crui_lvgl_heap.h"

#include <stdlib.h>

static void* given;

void crui_give_lvgl_heap(void* memory) { given = memory; }

void* crui_lvgl_pool(size_t bytes) {
  (void)bytes;
  if (given == NULL) abort(); /* crui::application was given no .heap */
  return given;
}
