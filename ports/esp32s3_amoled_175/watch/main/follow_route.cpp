#include "follow_route.hpp"

#include "drawable.hpp"
#include "route_answer.hpp"

#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include <screens/pages.hpp>

#include <fixed_rtos.hpp>
#include <net.hpp>
#include <place.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace {

constexpr const char* tag = "route";

// The service's terms ask for a name of our own that says who asks.
constexpr const char* our_name = "ReflectWatch demo";

// A question is about 250 bytes. An answer is about 1 KB a turn and 6 bytes a point: 200 turns and 4000 points fit.
constexpr std::size_t longest_question = 512;
constexpr std::size_t longest_answer   = 256 * 1024;
// The handshake of TLS runs on this task's stack, which lies in the external RAM, as the weather's does.
constexpr std::uint32_t task_stack     = 12 * 1024;
constexpr UBaseType_t task_priority    = tskIDLE_PRIORITY;
constexpr TickType_t looks_again       = pdMS_TO_TICKS(200);

// Whose turn it is: the task that draws writes `request` while the desk is free and reads the answer once it has
// come, and the fetching task has both in between.
enum class desk_is { free, asked, answered };
constinit std::atomic<desk_is> desk{desk_is::free};
constinit watch::route_request request{};
constinit watch::answer came = watch::answer::nothing;
EXT_RAM_BSS_ATTR watch::route told;
EXT_RAM_BSS_ATTR route_answer::workspace work;

EXT_RAM_BSS_ATTR std::uint8_t answer_room[longest_answer];  // of the fetching task alone

// The streets in letters that the watch's fonts have, in `work.turns`.
void make_the_streets_drawable() {
  const auto turns = told.turns();
  for (std::size_t i = 0; i < turns.size(); ++i) {
    work.turns[i] = turns[i];
    drawable(turns[i].street, work.turns[i].street);
  }
}

watch::answer fetch(const watch::route_request& wanted) {
  std::array<char, longest_question> question;
  const auto asked = route_answer::question(wanted.from, wanted.to, wanted.how, question);
  if (!asked) return watch::answer::nothing;
  board::session valhalla{our_name};
  const auto bytes = valhalla.post(CONFIG_WATCH_ROUTE_SERVICE, {question.data(), *asked}, answer_room);
  const bool is_read =
    bytes && route_answer::read({reinterpret_cast<const char*>(answer_room), *bytes}, work, told);
  if (is_read) make_the_streets_drawable();
  return route_answer::meant_by(valhalla.answered(), is_read);
}

EXT_RAM_BSS_ATTR StackType_t fetcher_stack[task_stack];
DRAM_ATTR constinit StaticTask_t fetcher_block{};

void fetcher(void*) {
  for (;;) {
    vTaskDelay(looks_again);
    if (desk != desk_is::asked) continue;
    came = fetch(request);
    ESP_LOGI(tag, "%s; stack never used: %u bytes", came == watch::answer::a_route ? "a route" : "no route",
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
    desk = desk_is::answered;
  }
}

void hand_the_answer_over() {
  if (desk != desk_is::answered) return;
  if (came == watch::answer::a_route)
    watch::set_the_route(told.line(), std::span{work.turns}.first(told.turns().size()), told.takes());
  else watch::set_no_route(came);
  desk = desk_is::free;
}

// The receiver's place, and the place kept of an earlier fix, from which a route starts while there is none.
void tell_the_place() {
  if (const auto here = board::where()) watch::set_the_place({.latitude = here->latitude, .longitude = here->longitude});
  const auto kept = board::last_place();
  if (!kept) return watch::set_the_kept_place(std::nullopt);
  watch::set_the_kept_place(watch::ground_place{.latitude = kept->latitude, .longitude = kept->longitude});
}

}  // namespace

void follow_the_route() { board::start_task(fetcher, "route", fetcher_stack, fetcher_block, task_priority); }

void pass_the_route_on() {
  tell_the_place();
  hand_the_answer_over();
  if (desk != desk_is::free) return;
  const auto wanted = watch::take_a_route_request();
  if (!wanted) return;
  request = *wanted;
  desk    = desk_is::asked;
}
