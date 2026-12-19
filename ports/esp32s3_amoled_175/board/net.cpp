// Wi-Fi as a station, with ESP-IDF's own store for the network's name and password, and its HTTP client.

#include "net.hpp"

#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs.h"

#include <atomic>
#include <cstring>

namespace board {
namespace {

constexpr const char* tag = "net";
constexpr int answer_in_ms = 10'000;
constexpr int ok_status    = 200;

constinit std::atomic<bool> has_address{false};
constinit bool started = false;

// The network is kept here, in the board's NVS beside the phone's keys: Wi-Fi's own store does not fit in
// that partition, and the partition stays as it is because it holds the pairing.
constexpr const char* kept_in   = "net";
constexpr const char* name_key  = "name";
constexpr const char* word_key  = "word";

bool keep(const wifi_config_t& network) {
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READWRITE, &store) != ESP_OK) return false;
  const bool kept =
    nvs_set_str(store, name_key, reinterpret_cast<const char*>(network.sta.ssid)) == ESP_OK &&
    nvs_set_str(store, word_key, reinterpret_cast<const char*>(network.sta.password)) == ESP_OK &&
    nvs_commit(store) == ESP_OK;
  nvs_close(store);
  return kept;
}

// The kept network, with an empty name when none is kept.
wifi_config_t kept() {
  wifi_config_t network{};
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READONLY, &store) != ESP_OK) return network;
  std::size_t name_room = sizeof network.sta.ssid, word_room = sizeof network.sta.password;
  if (nvs_get_str(store, name_key, reinterpret_cast<char*>(network.sta.ssid), &name_room) != ESP_OK ||
      nvs_get_str(store, word_key, reinterpret_cast<char*>(network.sta.password), &word_room) != ESP_OK)
    network = {};
  nvs_close(store);
  return network;
}

bool has_a_name(const wifi_config_t& network) { return network.sta.ssid[0] != 0; }
constinit std::atomic<bool> said_not_joined{false};
constinit std::atomic<bool> joins{false};  // whether a network is known, so that joining is tried

void heard(void*, esp_event_base_t base, std::int32_t id, void*) {
  if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    has_address = true;
    ESP_LOGI(tag, "online");
    return;
  }
  if (base != WIFI_EVENT) return;
  if (id == WIFI_EVENT_STA_DISCONNECTED) {
    if (has_address.exchange(false)) ESP_LOGI(tag, "offline");
    else if (!said_not_joined.exchange(true)) ESP_LOGW(tag, "the network is not joined yet (not found, a wrong password, or only slow to answer)");
    if (joins) esp_wifi_connect();
  } else if (id == WIFI_EVENT_STA_START && joins) {
    esp_wifi_connect();
  }
}

bool listens() {
  return esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, heard, nullptr, nullptr) == ESP_OK &&
         esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, heard, nullptr, nullptr) == ESP_OK;
}

}  // namespace

bool start_net() {
  ESP_LOGI(tag, "the chip's own RAM before Wi-Fi: %u free, the largest piece %u",
           static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
           static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
  // Wi-Fi's own lines name the network it joins: only its warnings are let through.
  esp_log_level_set("wifi", ESP_LOG_WARN);
  // Another part of the program may have made the loop of events already.
  const esp_err_t loop = esp_event_loop_create_default();
  if (esp_netif_init() != ESP_OK || (loop != ESP_OK && loop != ESP_ERR_INVALID_STATE)) {
    ESP_LOGE(tag, "no network stack");
    return false;
  }
  esp_netif_create_default_wifi_sta();
  const wifi_init_config_t radio = WIFI_INIT_CONFIG_DEFAULT();
  wifi_config_t network = kept();
  joins                 = has_a_name(network);
  started = esp_wifi_init(&radio) == ESP_OK && listens() && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK &&
            esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK &&
            (!joins || esp_wifi_set_config(WIFI_IF_STA, &network) == ESP_OK) && esp_wifi_start() == ESP_OK;
  ESP_LOGI(tag, "%s; the chip's own RAM: %u free", started ? "Wi-Fi started" : "no Wi-Fi",
           static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
  return started;
}

void join(const char* name, const char* password) {
  if (!started) {
    ESP_LOGE(tag, "Wi-Fi did not start: the network is not kept");
    return;
  }
  wifi_config_t network{};
  std::strncpy(reinterpret_cast<char*>(network.sta.ssid), name, sizeof network.sta.ssid);
  std::strncpy(reinterpret_cast<char*>(network.sta.password), password, sizeof network.sta.password);
  // The longest name and password fill their arrays with no end: one byte less is kept.
  network.sta.ssid[sizeof network.sta.ssid - 1]         = 0;
  network.sta.password[sizeof network.sta.password - 1] = 0;
  esp_wifi_disconnect();
  if (!keep(network) || esp_wifi_set_config(WIFI_IF_STA, &network) != ESP_OK) {
    ESP_LOGE(tag, "the network was not kept");
    return;
  }
  said_not_joined = false;
  joins = true;
  ESP_LOGI(tag, "a network is kept");
  esp_wifi_connect();
}

bool online() { return has_address; }

std::optional<std::size_t> fetch(const char* url, std::span<char> into) {
  if (!online()) return std::nullopt;
  esp_http_client_config_t config{};
  config.url               = url;
  config.timeout_ms        = answer_in_ms;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  const esp_http_client_handle_t client = esp_http_client_init(&config);
  if (client == nullptr) return std::nullopt;
  std::optional<std::size_t> came;
  if (esp_http_client_open(client, 0) == ESP_OK) {
    esp_http_client_fetch_headers(client);
    const int read = esp_http_client_read_response(client, into.data(), static_cast<int>(into.size()));
    const bool whole = esp_http_client_is_complete_data_received(client);
    if (esp_http_client_get_status_code(client) == ok_status && read >= 0 && whole)
      came = static_cast<std::size_t>(read);
    ESP_LOGI(tag, "an answer of %d bytes, status %d", read, esp_http_client_get_status_code(client));
  }
  esp_http_client_cleanup(client);
  return came;
}

}  // namespace board
