#include "clock.hpp"

#include "fixed_rtos.hpp"
#include "local_clock.hpp"
#include "net.hpp"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "nvs.h"

#include <sys/time.h>

#include <cstdint>
#include <mutex>

namespace board {
namespace {

constexpr const char* tag = "clock";
// A public service that any device may ask. The names of pool.ntp.org are not for a program's default.
constexpr const char* time_server = "time.cloudflare.com";
constexpr const char* kept_in     = "clock";
constexpr const char* kept_as     = "zone";

// The link to the phone, the network, the weather and the page each run in a task of their own.
constinit fixed_mutex guard;
constinit local_clock clock;

std::chrono::seconds running() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::microseconds{esp_timer_get_time()});
}

std::optional<std::chrono::seconds> read_the_kept_zone() {
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READONLY, &store) != ESP_OK) return std::nullopt;
  std::int32_t ahead = 0;
  const bool read    = nvs_get_i32(store, kept_as, &ahead) == ESP_OK;
  nvs_close(store);
  if (!read) return std::nullopt;
  return std::chrono::seconds{ahead};
}

bool write_the_zone(std::chrono::seconds ahead) {
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READWRITE, &store) != ESP_OK) return false;
  const bool written =
    nvs_set_i32(store, kept_as, static_cast<std::int32_t>(ahead.count())) == ESP_OK && nvs_commit(store) == ESP_OK;
  nvs_close(store);
  return written;
}

// ESP-IDF has set the system clock when it calls this.
void synchronized(timeval* told) {
  {
    const std::scoped_lock lock{guard};
    clock.told_universal(std::chrono::seconds{told->tv_sec}, running());
  }
  ESP_LOGI(tag, "a time server told the time");
}

void came_online(void*, esp_event_base_t, std::int32_t, void*) { esp_netif_sntp_start(); }

constinit std::optional<std::chrono::seconds> kept;

}  // namespace

bool start_clock() {
  kept = read_the_kept_zone();
  if (kept) {
    const std::scoped_lock lock{guard};
    if (!clock.zone()) clock.told_zone(*kept);
  }
  esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG(time_server);
  config.wait_for_sync     = false;
  config.start             = false;  // asked once there is a network, so that no first try is lost
  config.sync_cb           = synchronized;
  if (esp_netif_sntp_init(&config) != ESP_OK ||
      esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, came_online, nullptr, nullptr) != ESP_OK)
    return false;
  if (online()) esp_netif_sntp_start();  // the address came before the handler did
  return true;
}

std::optional<std::chrono::seconds> local_time() {
  std::optional<std::chrono::seconds> zone, now;
  {
    const std::scoped_lock lock{guard};
    zone = clock.zone();
    now  = clock.local(running());
  }
  if (zone && zone != kept) {
    kept = zone;  // tried once for each zone: a flash that takes no writes is not asked again and again
    ESP_LOGI(tag, "the zone is %d minutes ahead, %skept", static_cast<int>(zone->count() / 60),
             write_the_zone(*zone) ? "" : "not ");
  }
  return now;
}

void told_zone(std::chrono::seconds ahead) {
  const std::scoped_lock lock{guard};
  clock.told_zone(ahead);
}

void told_local(std::chrono::seconds local) {
  const std::scoped_lock lock{guard};
  clock.told_local(local, running());
  if (clock.knows_universal()) return;
  // Until a server is asked the system clock follows the phone: the age of a stored file needs a date.
  const timeval now{.tv_sec = (local - clock.zone().value_or(std::chrono::seconds{0})).count(), .tv_usec = 0};
  settimeofday(&now, nullptr);
}

}  // namespace board
