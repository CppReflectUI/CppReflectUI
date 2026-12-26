#include "follow_calendar.hpp"

#include "drawable.hpp"
#include "ical.hpp"

#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"

#include <calendar.hpp>

#include <calendar_link.hpp>
#include <fixed_rtos.hpp>
#include <net.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <memory>
#include <new>
#include <optional>
#include <ratio>
#include <span>
#include <string_view>

namespace {

using std::chrono::days;
using std::chrono::seconds;

constexpr const char* tag = "calendar";

constexpr seconds fetches_again = std::chrono::minutes{30};
constexpr seconds tries_again   = std::chrono::minutes{1};
constexpr TickType_t looks_again = pdMS_TO_TICKS(1000);
// The handshake of TLS runs on this task's stack, which lies in the external RAM, as the weather's does.
constexpr std::uint32_t task_stack  = 16 * 1024;
constexpr UBaseType_t task_priority = tskIDLE_PRIORITY;

// The days the agenda shows, and one more, so that tomorrow is there when midnight has passed.
constexpr int days_read = 4;

// A zone on Earth is at most this far from the universal time: more says that one of the two clocks is not set.
constexpr seconds furthest_zone = std::chrono::hours{14};
using quarters = std::chrono::duration<std::int64_t, std::ratio<15 * 60>>;  // the zones are whole ones apart

// 0 until the watch knows the time.
constinit std::atomic<std::int64_t> wall_now{0};

// What the task that draws takes. The fetching task writes it only while `is_told` is false.
struct told_calendar {
  watch::calendar_is is;
  std::size_t count;
  int not_shown;
  std::array<watch::appointment, watch::most_appointments> entries;
};
EXT_RAM_BSS_ATTR told_calendar told;
constinit std::atomic<bool> is_told{false};

EXT_RAM_BSS_ATTR std::array<ical::entry, watch::most_appointments> room;
EXT_RAM_BSS_ATTR char link[board::link_bytes];
alignas(ical::reader) EXT_RAM_BSS_ATTR std::byte reader_room[sizeof(ical::reader)];

watch::appointment as_appointment(const ical::entry& e) {
  watch::appointment out{.from = e.from, .to = e.to, .whole_days = e.whole_days};
  drawable(e.title.data(), out.title);
  drawable(e.place.data(), out.place);
  return out;
}

void wait_until_taken() {
  while (is_told) vTaskDelay(looks_again);
}

void tell(watch::calendar_is is, std::span<const ical::entry> entries = {}, int not_shown = 0) {
  wait_until_taken();
  told.is        = is;
  told.count     = entries.size();
  told.not_shown = not_shown;
  for (std::size_t i = 0; i < entries.size(); ++i) told.entries[i] = as_appointment(entries[i]);
  is_told = true;
}

// How far the wall is ahead of the universal time, once both are known.
std::optional<seconds> ahead_of(seconds wall) {
  const seconds apart = wall - seconds{std::time(nullptr)};
  const seconds ahead = std::chrono::round<quarters>(apart);
  if (ahead > furthest_zone || ahead < -furthest_zone) return std::nullopt;
  return ahead;
}

enum class outcome { read, not_read, no_calendar };

outcome fetch_once(seconds wall) {
  const auto ahead = ahead_of(wall);
  if (!ahead || !board::online()) return outcome::not_read;
  const std::chrono::local_seconds now{wall};
  const ical::asked_days asked{
    .first = std::chrono::floor<days>(now) - days{1}, .count = days_read, .ahead = *ahead, .now = now};
  auto* const reader = new (reader_room) ical::reader{asked, room};
  const int status   = board::fetch_long(
    link, [](void* to, std::string_view piece) { static_cast<ical::reader*>(to)->take(piece); }, reader);
  constexpr int ok        = 200;
  const ical::result read = reader->finish();
  const bool is_whole     = status == ok && read.complete;
  std::destroy_at(reader);
  ESP_LOGI(tag, "%s: %u entries, %u without room, %u not understood", is_whole ? "read" : "not read",
           static_cast<unsigned>(read.entries), static_cast<unsigned>(read.left_out),
           static_cast<unsigned>(read.not_read));
  if (!is_whole) return status == 0 ? outcome::not_read : outcome::no_calendar;
  tell(watch::calendar_is::read, std::span{room}.first(read.entries), static_cast<int>(read.left_out + read.not_read));
  return outcome::read;
}

// When the calendar is fetched the next time.
struct plan {
  unsigned link_told = 0;
  bool has_link      = false;
  bool was_read      = false;  // since the link was told
  seconds next{};               // on the wall
  std::int64_t day   = 0;      // of the last fetch

  void look_at_the_link() {
    link_told = board::calendar_links_told();
    has_link  = board::read_the_calendar_link(link);
    was_read  = false;
    next      = {};
    tell(has_link ? watch::calendar_is::awaited : watch::calendar_is::missing);
  }

  bool is_due(seconds wall) const {
    // A clock that was set back would otherwise wait for a time that is far away.
    const bool waits = wall < next && next - wall <= fetches_again;
    return has_link && wall != seconds{} && (!waits || std::chrono::floor<days>(wall).count() != day);
  }

  void fetch(seconds wall) {
    const outcome how = fetch_once(wall);
    was_read          = was_read || how == outcome::read;
    // What the agenda shows from before is better than word of a failure.
    if (how == outcome::no_calendar && !was_read) tell(watch::calendar_is::no_calendar_there);
    next = wall + (how == outcome::read ? fetches_again : tries_again);
    day  = std::chrono::floor<days>(wall).count();
  }
};

EXT_RAM_BSS_ATTR StackType_t fetcher_stack[task_stack];
DRAM_ATTR constinit StaticTask_t fetcher_block{};

void fetcher(void*) {
  plan p;
  p.look_at_the_link();
  for (;;) {
    if (p.link_told != board::calendar_links_told()) p.look_at_the_link();
    const seconds wall{wall_now};
    if (p.is_due(wall)) p.fetch(wall);
    vTaskDelay(looks_again);
  }
}

}  // namespace

void follow_the_calendar() {
  board::start_calendar_link();
  board::start_task(fetcher, "calendar", fetcher_stack, fetcher_block, task_priority);
}

void show_the_calendar(std::optional<seconds> local) {
  if (local) {
    wall_now = local->count();
    watch::set_wall_time(std::chrono::local_seconds{*local});
  }
  if (!is_told) return;
  watch::set_calendar(told.is, std::span{told.entries}.first(told.count), told.not_shown);
  is_told = false;
}
