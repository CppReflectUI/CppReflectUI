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
constexpr TickType_t looks_again  = pdMS_TO_TICKS(500);
constexpr TickType_t after_a_miss = pdMS_TO_TICKS(30 * 1000);
// The handshake of TLS runs on this task's stack, which lies in the external RAM.
constexpr std::uint32_t task_stack  = 12 * 1024;
constexpr UBaseType_t task_priority = 2;

// The files that were fetched, kept so that a tile is asked for once while the watch runs: each in memory of
// its own size, up to a sum, so a map that is moved about and back asks for nothing. A tile of a town was 14
// to 41 KB.
constexpr std::size_t largest_file = 64 * 1024;
constexpr std::size_t kept_files   = 96;
constexpr std::size_t kept_bytes   = 2 * 1024 * 1024;

struct kept {
  watch::tile which{};
  std::size_t bytes   = 0;  // 0: holds nothing
  std::uint32_t stamp = 0;  // when it was last in a view
  std::uint8_t* file  = nullptr;
};

// Under `guard`: the fetching task writes, the drawing task reads.
constinit SemaphoreHandle_t guard = nullptr;
constinit std::array<kept, kept_files> files{};
// The wearer's place as the fetching task read it, for the page; and the centre of the page's view, for
// the fetching task. The page is touched by the drawing task alone.
constinit watch::map_point home{};
constinit bool home_is_new = false;
constinit watch::map_point wanted{};
constinit bool is_wanted = false;

constinit std::atomic<bool> map_is_open{false};
constinit std::uint8_t* arrived = nullptr;  // room for the file that is being fetched
constinit std::uint32_t views   = 0;

static_assert(watch::map_picture::stride() == static_cast<std::size_t>(watch::tile_pixels) * 2,
              "png_rows writes rows with no padding");

kept* kept_of(const watch::tile& which) {
  const auto found = std::ranges::find_if(files, [&](const kept& k) { return k.bytes != 0 && k.which == which; });
  return found == files.end() ? nullptr : &*found;
}

void* extra(std::size_t bytes) { return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM); }

constinit std::size_t kept_sum = 0;

// Lets go of the kept file that was in a view longest ago. False when none is kept.
bool drop_the_oldest() {
  const auto held = [](const kept& k) { return k.bytes != 0; };
  if (std::ranges::none_of(files, held)) return false;
  kept& gone = *std::ranges::min_element(files, {}, [](const kept& k) { return k.bytes == 0 ? UINT32_MAX : k.stamp; });
  heap_caps_free(gone.file);
  kept_sum -= gone.bytes;
  gone = {};
  return true;
}

// Memory for one more file, made by letting older files go while the sum or the heap asks for it.
std::uint8_t* room_for(std::size_t bytes) {
  while (kept_sum + bytes > kept_bytes && drop_the_oldest()) {}
  auto* room = static_cast<std::uint8_t*>(extra(bytes));
  while (room == nullptr && drop_the_oldest()) room = static_cast<std::uint8_t*>(extra(bytes));
  return room;
}

kept* a_free_place() {
  auto free = std::ranges::find_if(files, [](const kept& k) { return k.bytes == 0; });
  if (free == files.end() && drop_the_oldest()) free = std::ranges::find_if(files, [](const kept& k) { return k.bytes == 0; });
  return free == files.end() ? nullptr : &*free;
}

void keep(const watch::tile& which, std::size_t bytes) {
  xSemaphoreTake(guard, portMAX_DELAY);
  kept* into          = a_free_place();
  std::uint8_t* room = into == nullptr ? nullptr : room_for(bytes);
  if (room != nullptr) {
    std::memcpy(room, arrived, bytes);
    *into = {.which = which, .bytes = bytes, .stamp = views, .file = room};
    kept_sum += bytes;
  }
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

// Hands the page the wearer's place, when the receiver has one and it is another than before.
void say_where(const std::optional<board::place>& here) {
  if (!here) return;
  const watch::map_point at = watch::point_of(here->latitude, here->longitude, zoom);
  xSemaphoreTake(guard, portMAX_DELAY);
  home_is_new = home_is_new || !(at == home);
  home        = at;
  xSemaphoreGive(guard);
}

// The centre the page shows, once it has stood still from one look to the next: tiles are asked for where
// the map rests, never for what a finger only passes over.
std::optional<watch::map_point> where_it_rests() {
  static constinit watch::map_point before{};
  xSemaphoreTake(guard, portMAX_DELAY);
  const bool rests = is_wanted && wanted == before;
  before           = wanted;
  const auto at    = wanted;
  xSemaphoreGive(guard);
  return rests ? std::optional{at} : std::nullopt;
}

// One look: true when there was nothing to do or the view is whole.
bool look(board::session& osm) {
  say_where(board::where());
  const auto centre = where_it_rests();
  if (!map_is_open.load() || !centre || !board::online()) return true;
  return fill(osm, watch::tiles_at(*centre, watch::across)) || !map_is_open.load();
}

void fetcher(void*) {
  board::session osm{our_name};
  for (;;) vTaskDelay(look(osm) ? looks_again : after_a_miss);
}

bool make_room() {
  arrived = static_cast<std::uint8_t*>(extra(largest_file));
  return arrived != nullptr;
}

constinit std::array<watch::tile, std::tuple_size_v<watch::tile_view>> drawn{};
constinit std::array<bool, std::tuple_size_v<watch::tile_view>> is_drawn{};

// Whether the slot lacks a tile that is kept.
bool waits(std::size_t slot, const watch::placed_tile& placed) {
  return placed.exists && !(is_drawn[slot] && drawn[slot] == placed.which) && kept_of(placed.which) != nullptr;
}

// Draws the tile of a slot from its kept file and tells the page.
void draw(std::size_t slot, const watch::placed_tile& placed) {
  const kept* held            = kept_of(placed.which);
  watch::map_picture& picture = watch::map_tile(static_cast<int>(slot));
  if (!png_rows::decode({held->file, held->bytes}, picture.rows())) ESP_LOGW(tag, "a tile was not read");
  picture.changed();
  drawn[slot] = placed.which, is_drawn[slot] = true;
  watch::map_holds(static_cast<int>(slot), placed.which);
}

// Draws one tile of the view that is kept and not shown, so that a pass of the loop stays short.
void draw_one(const watch::tile_view& view) {
  for (std::size_t slot = 0; slot < view.size(); ++slot)
    if (waits(slot, view[slot])) return draw(slot, view[slot]);
}

// Under `guard`: gives the page its home, takes the centre it shows, and draws one kept tile of the view
// as it is now: a tile that is kept shows while the finger still moves, with no wait for the map to rest.
void hand_over() {
  if (home_is_new) watch::set_map_home(home), home_is_new = false, is_wanted = true;
  if (!is_wanted) return;
  wanted = watch::map_centre();
  draw_one(watch::tiles_at(wanted, watch::across));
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
  hand_over();
  xSemaphoreGive(guard);
}
