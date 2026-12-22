#include "follow_map.hpp"

#include "png_rows.hpp"
#include "screens/pages.hpp"
#include "shell.hpp"
#include "tile_store.hpp"
#include "tiles.hpp"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"

#include <card.hpp>
#include <net.hpp>
#include <place.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <optional>
#include <span>

namespace {

constexpr const char* tag = "map";

// What OpenStreetMap's tile policy asks for: its address, and a name of our own that says who asks.
constexpr const char* tile_address = "https://tile.openstreetmap.org/%d/%ld/%ld.png";
constexpr const char* our_name     = "ReflectWatch demo";
constexpr std::size_t longest_address = 96;

constexpr int zoom = 15;  // streets show, and a tile is about 800 m at latitude 52
constexpr TickType_t looks_again = pdMS_TO_TICKS(500);
// The handshake of TLS runs on this task's stack, which lies in the external RAM.
constexpr std::uint32_t task_stack  = 12 * 1024;
// Below the task that draws, so that a fetch never takes its core from a frame.
constexpr UBaseType_t task_priority = tskIDLE_PRIORITY;

// The fetched files are stored on the card too, and read from there before the server is asked, so a place
// seen before shows after a restart with no network. A tile a week old is asked about again. The store holds
// 256 MB; a tile of a town is some 27 KB, so the index has room for more tiles than that is.
constexpr const char* stored_in         = "/card/tiles";
constexpr std::uint64_t stored_bytes    = 256ULL * 1024 * 1024;
constexpr std::size_t stored_tiles      = 12'000;
constexpr TickType_t saves_the_index    = pdMS_TO_TICKS(60'000);
constexpr std::time_t clock_is_set_from = 1'767'225'600;  // 2026-01-01: before that nothing set the watch's clock
constexpr int not_modified              = 304;

// The files that were fetched or read from the card, kept so that a tile is asked for once while the watch
// runs: each in memory of its own size, up to a sum, so a map that is moved about and back asks for nothing. A tile of a town was 14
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
constinit bool has_home    = false;
constinit watch::map_point wanted{};
constinit bool is_wanted = false;

constinit std::atomic<bool> map_is_open{false};
constinit std::uint8_t* arrived = nullptr;  // room for the file that is being fetched
constinit std::uint32_t views   = 0;
// The fetching task's alone.
constinit std::optional<tile_store::store> stored;

tile_store::seconds now() {
  const std::time_t told = std::time(nullptr);
  return told < clock_is_set_from ? 0 : static_cast<tile_store::seconds>(told);
}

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

// Whether the tile is kept now, reading it from the card when only that has it. No request is made.
bool have_stored(const watch::tile& which) {
  if (kept* held = kept_of(which)) return held->stamp = views, true;
  const auto came = stored->read(which, {arrived, largest_file}, now());
  if (came) keep(which, *came);
  return came.has_value();
}

// Asks the server for the tile, into `arrived`; with `since` only for one that changed after that time.
std::optional<std::size_t> ask(board::session& osm, const watch::tile& which, std::optional<std::time_t> since) {
  char address[longest_address];
  std::snprintf(address, sizeof address, tile_address, which.zoom, static_cast<long>(which.x),
                static_cast<long>(which.y));
  return osm.get(address, {arrived, largest_file}, since);
}

// Drops the tile from memory, for a newer file of it to take its place.
void drop(const watch::tile& which) {
  xSemaphoreTake(guard, portMAX_DELAY);
  if (kept* old = kept_of(which)) {
    heap_caps_free(old->file);
    kept_sum -= old->bytes;
    *old = {};
  }
  xSemaphoreGive(guard);
}

void take(const watch::tile& which, std::size_t bytes) {
  drop(which);
  keep(which, bytes);
  if (!stored->keep(which, {arrived, bytes}, now())) ESP_LOGW(tag, "a tile was not stored on the card");
}

// Asks whether a stored tile that is a week old has changed. A changed one shows when it is next decoded.
// False when the server was asked and did not answer.
bool refresh(board::session& osm, const watch::tile& which) {
  const auto due = stored->due(which, now());
  if (!due) return true;
  const std::optional<std::time_t> since =
    *due == 0 ? std::nullopt : std::optional<std::time_t>{static_cast<std::time_t>(*due)};
  if (const auto came = ask(osm, which, since)) return take(which, *came), true;
  if (osm.answered() != not_modified) return false;
  stored->renewed(which, now());
  return true;
}

// Whether the tile is kept and not too old, fetching it when neither memory nor the card has it.
bool have(board::session& osm, const watch::tile& which) {
  if (have_stored(which)) return refresh(osm, which);
  const auto came = ask(osm, which, std::nullopt);
  if (came) take(which, *came);
  return came.has_value();
}

// Reads what the card has of the view into memory. The console says how many, never which: a tile's number
// tells the place.
void load(const watch::tile_view& view) {
  int loaded = 0;
  for (const watch::placed_tile& placed : view)
    if (placed.exists && kept_of(placed.which) == nullptr) loaded += have_stored(placed.which);
  if (loaded != 0) ESP_LOGI(tag, "%d tiles read from the card", loaded);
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
    if (!placed.exists) continue;
    if (!have(osm, placed.which)) return false;
    stored->shown(placed.which, now());
  }
  stored->save();  // a fetched tile's age is kept at once
  return true;
}

// The size of the street names the wearer chose, kept in flash; half as large again until one was chosen.
// The task that draws calls it: it alone may touch the page.
constexpr const char* names_in = "map";
constexpr const char* names_as = "names";

watch::map_names read_the_names() {
  std::uint8_t kept = static_cast<std::uint8_t>(watch::map_names::half_again);
  nvs_handle_t flash = 0;
  if (nvs_open(names_in, NVS_READONLY, &flash) == ESP_OK) {
    nvs_get_u8(flash, names_as, &kept);
    nvs_close(flash);
  }
  return static_cast<watch::map_names>(std::min(kept, static_cast<std::uint8_t>(watch::map_names::twice)));
}

void write_the_names(watch::map_names chosen) {
  nvs_handle_t flash = 0;
  if (nvs_open(names_in, NVS_READWRITE, &flash) != ESP_OK) return;
  if (nvs_set_u8(flash, names_as, static_cast<std::uint8_t>(chosen)) != ESP_OK || nvs_commit(flash) != ESP_OK)
    ESP_LOGW(tag, "the size of the names was not kept");
  nvs_close(flash);
}

void keep_the_names() {
  static constinit std::optional<watch::map_names> kept;
  if (!kept) {
    kept = read_the_names();
    watch::set_map_names(*kept);
  } else if (watch::map_names_chosen() != *kept) {
    kept = watch::map_names_chosen();
    write_the_names(*kept);
  }
}

// The index also notes when a tile was shown, which is written now and then.
void save_now_and_then() {
  static constinit TickType_t saved = 0;
  if (xTaskGetTickCount() - saved < saves_the_index) return;
  saved = xTaskGetTickCount();
  stored->save();
}

// Hands the page the wearer's place, when there is one and it is another than before.
void say_where(const std::optional<board::place>& here) {
  if (!here) return;
  const watch::map_point at = watch::point_of(here->latitude, here->longitude, zoom);
  xSemaphoreTake(guard, portMAX_DELAY);
  home_is_new = home_is_new || !(at == home);
  home        = at;
  has_home    = true;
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

// Where the wearer is, when that is known: the view a map opens at.
std::optional<watch::map_point> where_home_is() {
  xSemaphoreTake(guard, portMAX_DELAY);
  const auto at = has_home ? std::optional{home} : std::nullopt;
  xSemaphoreGive(guard);
  return at;
}

// One look: true when there was nothing to do or the view is whole.
bool look(board::session& osm) {
  say_where(board::last_place());
  const auto centre = where_it_rests();
  // The card first, with no network and before the map is opened, so that it opens with its tiles.
  if (const auto view = centre ? centre : where_home_is()) load(watch::tiles_at(*view, watch::across));
  if (!map_is_open.load() || !centre || !board::online()) return true;
  return fill(osm, watch::tiles_at(*centre, watch::across)) || !map_is_open.load();
}

void fetcher(void*) {
  board::session osm{our_name};
  watch::tile_misses misses;
  stored->open();
  ESP_LOGI(tag, "%u tiles on the card, %u of an unknown age", static_cast<unsigned>(stored->tiles()),
           static_cast<unsigned>(stored->of_unknown_age()));
  for (;;) {
    save_now_and_then();
    if (look(osm)) {
      misses.came();
      vTaskDelay(looks_again);
    } else {
      vTaskDelay(pdMS_TO_TICKS(misses.missed(osm.answered() != 0).count()));
    }
  }
}

// A few tiles as pixels. A tile of the view that is not kept is shown from kept tiles of the zooms beside
// it until it has come: its part of a tile further out, enlarged, or its four quarters of the zoom nearer,
// each at half its size. A change of the zoom so shows the map it had at once, coarse, and the tiles of the
// new zoom take its place one by one.
constexpr int side              = watch::tile_pixels;
constexpr std::size_t tile_bytes = static_cast<std::size_t>(side) * side * sizeof(std::uint16_t);
constexpr int furthest_out      = 2;  // a pixel of the stand-in is at most four pixels wide
constexpr std::size_t opened_tiles = 6;  // the four quarters of one tile, and the next slot's first two
struct opened {
  watch::tile which{};
  bool any              = false;
  std::uint32_t used    = 0;
  std::uint16_t* pixels = nullptr;
};
constinit std::array<opened, opened_tiles> open_tiles{};
constinit std::uint32_t uses = 0;
constinit bool may_decode    = false;  // a pass of the loop decodes one file: a decode takes the time of frames

bool make_room() {
  auto* index = static_cast<tile_store::entry*>(extra(stored_tiles * sizeof(tile_store::entry)));
  if (index == nullptr) return false;
  stored.emplace(stored_in, std::span{index, stored_tiles}, stored_bytes);
  arrived = static_cast<std::uint8_t*>(extra(largest_file));
  for (opened& o : open_tiles) o.pixels = static_cast<std::uint16_t*>(extra(tile_bytes));
  return arrived != nullptr && std::ranges::all_of(open_tiles, [](const opened& o) { return o.pixels != nullptr; });
}

// What each slot's picture shows now.
struct showing {
  watch::tile which{};
  bool any   = false;
  bool sharp = false;
};
constinit std::array<showing, std::tuple_size_v<watch::tile_view>> shows{};

bool shows_it(std::size_t slot, const watch::tile& which) { return shows[slot].any && shows[slot].which == which; }

std::uint16_t* pixels_of(std::size_t slot) {
  return reinterpret_cast<std::uint16_t*>(watch::map_tile(static_cast<int>(slot)).rows().data());
}

void say_it_shows(std::size_t slot, const watch::tile& which, bool sharp) {
  watch::map_tile(static_cast<int>(slot)).changed();
  shows[slot] = {.which = which, .any = true, .sharp = sharp};
  watch::map_holds(static_cast<int>(slot), which);
}

// Decodes a kept file over the opened tile used longest ago.
const opened* open_it(const kept& held, const watch::tile& which) {
  opened& into = *std::ranges::min_element(open_tiles, {}, [](const opened& o) { return o.any ? o.used : 0; });
  into.any     = png_rows::decode({held.file, held.bytes}, {reinterpret_cast<std::uint8_t*>(into.pixels), tile_bytes});
  into.which = which, into.used = ++uses;
  may_decode = false;
  return into.any ? &into : nullptr;
}

// A kept tile as pixels: one that is open, or, when this pass may still decode, opened now.
const opened* pixels_of(const watch::tile& which) {
  const auto found = std::ranges::find_if(open_tiles, [&](const opened& o) { return o.any && o.which == which; });
  if (found != open_tiles.end()) return found->used = ++uses, &*found;
  const kept* held = kept_of(which);
  return held != nullptr && may_decode ? open_it(*held, which) : nullptr;
}

// The tile itself, from its kept file. True when the file is kept, drawn in this pass or in a later one.
bool bring_sharp(std::size_t slot, const watch::tile& which) {
  const kept* held = kept_of(which);
  if (held == nullptr || !may_decode) return held != nullptr;
  if (!png_rows::decode({held->file, held->bytes}, watch::map_tile(static_cast<int>(slot)).rows()))
    ESP_LOGW(tag, "a tile was not read");
  may_decode = false;
  say_it_shows(slot, which, true);
  return true;
}

// The tile as its part of a kept tile further out, each pixel of the part as a square.
void enlarge(std::size_t slot, const watch::tile_part& part, const opened& from) {
  std::uint16_t* to = pixels_of(slot);
  const int grown   = side / part.side;
  for (int y = 0; y < side; ++y) {
    const std::uint16_t* row = from.pixels + (part.top + y / grown) * side + part.left;
    for (int x = 0; x < side; ++x) *to++ = row[x / grown];
  }
}

// True when a tile further out is kept: the slot shows its part of it now, or will once it is open.
bool bring_from_further_out(std::size_t slot, const watch::tile& which) {
  for (int steps = 1; steps <= furthest_out && steps <= which.zoom; ++steps) {
    const watch::tile_part part = watch::part_of(which, steps);
    if (kept_of(part.of) == nullptr) continue;
    if (const opened* from = pixels_of(part.of)) enlarge(slot, part, *from), say_it_shows(slot, which, false);
    return true;
  }
  return false;
}

// One quarter of the slot from a tile of the zoom nearer: every second pixel of every second row.
void shrink(std::size_t slot, int along, int down, const opened& from) {
  std::uint16_t* to = pixels_of(slot) + down * (side / 2) * side + along * (side / 2);
  for (int y = 0; y < side / 2; ++y)
    for (int x = 0; x < side / 2; ++x) to[y * side + x] = from.pixels[2 * y * side + 2 * x];
}

// The tile from its four quarters of the zoom nearer, when all four are kept and open.
void bring_from_nearer(std::size_t slot, const watch::tile& which) {
  std::array<const opened*, 4> from{};
  for (int q = 0; q < 4; ++q)
    if (kept_of(watch::quarter_of(which, q % 2, q / 2)) == nullptr) return;
  for (int q = 0; q < 4; ++q) from[static_cast<std::size_t>(q)] = pixels_of(watch::quarter_of(which, q % 2, q / 2));
  if (std::ranges::contains(from, nullptr)) return;
  for (int q = 0; q < 4; ++q) shrink(slot, q % 2, q / 2, *from[static_cast<std::size_t>(q)]);
  say_it_shows(slot, which, false);
}

// Brings one slot nearer to what the view wants there.
void bring(std::size_t slot, const watch::placed_tile& placed) {
  if (!placed.exists || (shows_it(slot, placed.which) && shows[slot].sharp)) return;
  if (bring_sharp(slot, placed.which) || shows_it(slot, placed.which)) return;
  if (!bring_from_further_out(slot, placed.which)) bring_from_nearer(slot, placed.which);
}

// Under `guard`: gives the page its home, takes the centre it shows, and draws what is kept for the view
// as it is now: a tile that is kept shows while the finger still moves, with no wait for the map to rest.
void hand_over() {
  if (home_is_new) watch::set_map_home(home), home_is_new = false, is_wanted = true;
  if (!is_wanted) return;
  wanted                      = watch::map_centre();
  const watch::tile_view view = watch::tiles_at(wanted, watch::across);
  may_decode                  = true;
  for (std::size_t slot = 0; slot < view.size(); ++slot) bring(slot, view[slot]);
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
  if (open) watch::set_map_signal({.heard = board::heard(), .fix = board::where().has_value()});
  keep_the_names();
  if (guard == nullptr || xSemaphoreTake(guard, 0) != pdTRUE) return;
  hand_over();
  xSemaphoreGive(guard);
}
