#include "follow_weather.hpp"

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <clock.hpp>
#include <fixed_rtos.hpp>
#include <net.hpp>
#include <place.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace {

constexpr const char* tag = "weather";

// Open-Meteo renews its current weather every quarter of an hour.
constexpr TickType_t fetches_again = pdMS_TO_TICKS(15 * 60 * 1000);
// Offline, with no place yet, or after an answer that was not read.
constexpr TickType_t tries_again = pdMS_TO_TICKS(30 * 1000);
// An answer is about 550 bytes, and the address about 220.
constexpr std::size_t longest_answer  = 1024;
constexpr std::size_t longest_address = 256;
// The handshake of TLS runs on this task's stack, which lies in the external RAM: the chip's own is short.
constexpr std::uint32_t task_stack    = 12 * 1024;
// Below the task that draws, so that a fetch never takes its core from a frame.
constexpr UBaseType_t task_priority   = tskIDLE_PRIORITY;

constinit QueueHandle_t fetched = nullptr;  // room for one: a newer answer replaces an older one not yet taken
DRAM_ATTR constinit StaticQueue_t fetched_block{};
DRAM_ATTR std::uint8_t fetched_room[sizeof(forecast::weather)];
EXT_RAM_BSS_ATTR StackType_t fetcher_stack[task_stack];
DRAM_ATTR constinit StaticTask_t fetcher_block{};

bool fetch_once() {
  const auto here = board::last_place();
  if (!here || !board::online()) return false;
  static char address[longest_address];
  static char answer[longest_answer];
  const board::place coarse = board::coarse(*here);
  if (!forecast::address(coarse.latitude, coarse.longitude, address)) return false;
  const auto came = board::fetch(address, answer);
  if (const auto ahead = came ? forecast::zone(std::string_view{answer, *came}) : std::nullopt) board::told_zone(*ahead);
  const auto read = came ? forecast::read(std::string_view{answer, *came}) : std::nullopt;
  // The answer repeats the place, so nothing of it is said here.
  ESP_LOGI(tag, "%s", read ? "an answer was read" : "no answer was read");
  if (read) xQueueOverwrite(fetched, &*read);
  return read.has_value();
}

void fetcher(void*) {
  for (;;) {
    const bool read = fetch_once();
    ESP_LOGI(tag, "stack never used: %u bytes; the chip's own RAM: %u free",
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
    vTaskDelay(read ? fetches_again : tries_again);
  }
}

}  // namespace

void follow_the_weather() {
  fetched = xQueueCreateStatic(1, sizeof(forecast::weather), fetched_room, &fetched_block);
  board::start_task(fetcher, "weather", fetcher_stack, fetcher_block, task_priority);
}

std::optional<forecast::weather> take_the_weather() {
  forecast::weather told{};
  if (fetched == nullptr || xQueueReceive(fetched, &told, 0) != pdTRUE) return std::nullopt;
  return told;
}
