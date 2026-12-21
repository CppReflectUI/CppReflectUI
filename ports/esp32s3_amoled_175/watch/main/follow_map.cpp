#include "follow_map.hpp"

#include "png_rows.hpp"
#include "screens/pages.hpp"
#include "shell.hpp"
#include "tiles.hpp"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include <net.hpp>
#include <place.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <span>

namespace {

constexpr const char* tag = "map";

// What OpenStreetMap's tile policy asks for: its address, and a name of our own that says who asks.
constexpr const char* tile_address = "https://tile.openstreetmap.org/%d/%ld/%ld.png";
constexpr const char* our_name     = "ReflectWatch demo";
constexpr std::size_t longest_address = 96;

constexpr int zoom = 15;  // streets show, and a tile is about 800 m at latitude 52
constexpr TickType_t looks_again  = pdMS_TO_TICKS(1000);
constexpr TickType_t after_a_miss = pdMS_TO_TICKS(30 * 1000);
// The handshake of TLS runs on this task's stack, which lies in the external RAM.
constexpr std::uint32_t task_stack  = 12 * 1024;
constexpr UBaseType_t task_priority = 2;

// The files that were fetched, kept so that a tile is asked for once: twice what a view shows, so a walk
// over a tile's edge and back asks for nothing. A tile of a town is 10 to 30 KB.
constexpr std::size_t largest_file = 64 * 1024;
constexpr std::size_t kept_files   = 2 * std::tuple_size_v<watch::tile_view>;

struct kept {
  watch::tile which{};
  std::size_t bytes   = 0;  // 0: holds nothing
  std::uint32_t stamp = 0;  // when it was last in a view
  std::uint8_t* file  = nullptr;
};

// Under `guard`: the fetching task writes, the drawing task reads.
constinit SemaphoreHandle_t guard = nullptr;
constinit std::array<kept, kept_files> files{};
constinit watch::tile_view ready{};  // the view whose tiles are all kept
constinit bool ready_is_new = false;

constinit std::atomic<bool> map_is_open{false};
constinit std::uint8_t* arrived = nullptr;  // room for the file that is being fetched
constinit std::uint32_t views   = 0;

static_assert(watch::map_picture::stride() == static_cast<std::size_t>(watch::tile_pixels) * 2,
              "png_rows writes rows with no padding");

kept* kept_of(const watch::tile& which) {
  const auto found = std::ranges::find_if(files, [&](const kept& k) { return k.bytes != 0 && k.which == which; });
  return found == files.end() ? nullptr : &*found;
}

// The kept file that was in a view longest ago: the one a new file replaces.
kept& oldest() {
  return *std::ranges::min_element(files, {}, [](const kept& k) { return k.bytes == 0 ? 0 : k.stamp; });
}

void keep(const watch::tile& which, std::size_t bytes) {
  xSemaphoreTake(guard, portMAX_DELAY);
  kept& into = oldest();
  std::memcpy(into.file, arrived, bytes);
  into.which = which, into.bytes = bytes, into.stamp = views;
  xSemaphoreGive(guard);
}

// Whether the tile is kept, fetching it when it is not.
bool have(board::session& osm, const watch::tile& which) {
  if (kept* held = kept_of(which)) return held->stamp = views, true;
  char address[longest_address];
  std::snprintf(address, sizeof address, tile_address, which.zoom, static_cast<long>(which.x),
                static_cast<long>(which.y));
  const auto came = osm.get(address, {arrived, largest_file});
  if (came) keep(which, *came);
  return came.has_value();
}

int missing(const watch::tile_view& view) {
  return static_cast<int>(
    std::ranges::count_if(view, [](const watch::placed_tile& t) { return t.exists && kept_of(t.which) == nullptr; }));
}

// Fetches what the view lacks. False when a tile did not come or the map was closed meanwhile.
bool fill(board::session& osm, const watch::tile_view& view) {
  ++views;
  if (const int lacks = missing(view)) ESP_LOGI(tag, "%d tiles to fetch", lacks);
  for (const watch::placed_tile& placed : view) {
    if (!map_is_open.load()) return false;
    if (placed.exists && !have(osm, placed.which)) return false;
  }
  return true;
}

void tell(const watch::tile_view& view) {
  xSemaphoreTake(guard, portMAX_DELAY);
  ready_is_new = ready_is_new || !(ready == view);
  ready        = view;
  xSemaphoreGive(guard);
}

// One look: true when there was nothing to do or the view is whole.
bool look(board::session& osm) {
  const auto here = board::where();
  if (!map_is_open.load() || !here || !board::online()) return true;
  const watch::tile_view view = watch::tiles_around(here->latitude, here->longitude, zoom, watch::across);
  if (!fill(osm, view)) return !map_is_open.load();
  tell(view);
  return true;
}

void fetcher(void*) {
  board::session osm{our_name};
  for (;;) vTaskDelay(look(osm) ? looks_again : after_a_miss);
}

void* extra(std::size_t bytes) { return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM); }

bool make_room() {
  arrived = static_cast<std::uint8_t*>(extra(largest_file));
  for (kept& k : files) k.file = static_cast<std::uint8_t*>(extra(largest_file));
  return arrived != nullptr && std::ranges::all_of(files, [](const kept& k) { return k.file != nullptr; });
}

constinit std::array<watch::tile, std::tuple_size_v<watch::tile_view>> drawn{};
constinit std::array<bool, std::tuple_size_v<watch::tile_view>> is_drawn{};

// Draws the tile of a slot from its kept file, unless the slot shows it already.
void draw(std::size_t slot, const watch::placed_tile& placed) {
  if (!placed.exists || (is_drawn[slot] && drawn[slot] == placed.which)) return;
  const kept* held = kept_of(placed.which);
  if (held == nullptr) return;
  watch::map_picture& picture = watch::map_tile(static_cast<int>(slot));
  if (!png_rows::decode({held->file, held->bytes}, picture.rows())) ESP_LOGW(tag, "a tile was not read");
  picture.changed();
  drawn[slot] = placed.which, is_drawn[slot] = true;
}

}  // namespace

bool follow_the_map() {
  guard = xSemaphoreCreateMutex();
  const bool started = guard != nullptr && make_room() &&
                       xTaskCreateWithCaps(fetcher, "map", task_stack, nullptr, task_priority, nullptr,
                                           MALLOC_CAP_SPIRAM) == pdPASS;
  if (!started) ESP_LOGW(tag, "the map's task did not start");
  return started;
}

void show_the_map(bool open) {
  if (map_is_open.exchange(open) != open) ESP_LOGI(tag, "the map is %s", open ? "open" : "closed");
  if (guard == nullptr || xSemaphoreTake(guard, 0) != pdTRUE) return;
  if (ready_is_new) {
    for (std::size_t slot = 0; slot < ready.size(); ++slot) draw(slot, ready[slot]);
    watch::set_map(ready.front().left, ready.front().top);
    ready_is_new = false;
    ESP_LOGI(tag, "the map is placed");
  }
  xSemaphoreGive(guard);
}
