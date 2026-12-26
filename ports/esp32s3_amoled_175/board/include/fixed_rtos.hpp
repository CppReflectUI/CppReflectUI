// FreeRTOS objects in memory that the program names, so that making one allocates nothing and cannot fail.
//
// Where the memory lies is the caller's to say. A control block (StaticTask_t, StaticSemaphore_t,
// StaticQueue_t, and so a fixed_mutex) must be in the chip's own RAM: the tick interrupt walks tasks and the
// lists inside queues while a write to the flash has the external RAM switched off. In a file whose zeroed data
// the linker moves to the external RAM, such an object carries DRAM_ATTR. A task's stack may be in either.

#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace board {

// A FreeRTOS mutex that holds its own control block, for std::lock_guard. It is made at its first use, by
// whichever task comes first, so it needs no start. Not for an interrupt. In the chip's own RAM.
class fixed_mutex {
 public:
  constexpr fixed_mutex() = default;
  fixed_mutex(const fixed_mutex&)            = delete;
  fixed_mutex& operator=(const fixed_mutex&) = delete;

  void lock() { xSemaphoreTake(made(), portMAX_DELAY); }
  // False when another task holds it: it does not wait.
  bool try_lock() { return xSemaphoreTake(made(), 0) == pdTRUE; }
  void unlock() { xSemaphoreGive(made()); }

 private:
  enum class stage : std::uint32_t { none, being_made, ready };

  SemaphoreHandle_t made() {
    stage seen = stage::none;
    if (stage_.compare_exchange_strong(seen, stage::being_made)) {
      handle_ = xSemaphoreCreateMutexStatic(&block_);
      stage_  = stage::ready;
    }
    // It waits by sleeping, so that a maker of a lower priority gets the core.
    while (stage_ != stage::ready) vTaskDelay(1);
    return handle_;
  }

  std::atomic<stage> stage_{stage::none};
  SemaphoreHandle_t handle_ = nullptr;
  StaticSemaphore_t block_{};
};

// Starts a task that runs for as long as the program does, on a stack and a control block that are its alone.
// The stack's size in bytes is the array's. `block` is in the chip's own RAM.
template <std::size_t Bytes>
void start_task(TaskFunction_t run, const char* name, StackType_t (&stack)[Bytes], StaticTask_t& block,
                UBaseType_t priority, BaseType_t core = tskNO_AFFINITY) {
  static_assert(sizeof(StackType_t) == 1, "ESP-IDF counts a stack in bytes");
  xTaskCreateStaticPinnedToCore(run, name, Bytes, nullptr, priority, stack, &block, core);
}

}  // namespace board
