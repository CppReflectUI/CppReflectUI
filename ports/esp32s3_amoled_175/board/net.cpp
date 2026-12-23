// Wi-Fi as a station, with ESP-IDF's own store for the network's name and password, and its HTTP client.

#include "net.hpp"

#include "joining.hpp"

#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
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

static_assert(net_reason::no_network == WIFI_REASON_NO_AP_FOUND);
static_assert(net_reason::no_fitting_security == WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY);
static_assert(net_reason::too_weak_security == WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD);
static_assert(net_reason::too_weak_signal == WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD);
static_assert(net_reason::keys_not_agreed == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT);
static_assert(net_reason::not_let_in == WIFI_REASON_AUTH_FAIL);
static_assert(net_reason::no_answer_to_the_keys == WIFI_REASON_HANDSHAKE_TIMEOUT);

// What the program and the timer want of Wi-Fi is told as events of our own, so that the task of the events
// alone touches the rules and the radio.
constexpr char wishes[] = "net wishes";
enum wish : std::int32_t { wish_join, wish_rested };
constexpr TickType_t longest_tell = pdMS_TO_TICKS(100);
constexpr std::uint64_t second_us = 1'000'000;

constinit joining rules{};
constinit wifi_config_t given{};
constinit esp_timer_handle_t rest_ends = nullptr;
constinit net_trouble said             = net_trouble::none;

bool tell(wish what, const void* with = nullptr, std::size_t bytes = 0) {
  return esp_event_post(wishes, what, with, bytes, longest_tell) == ESP_OK;
}

void rest_for(int seconds) { esp_timer_start_once(rest_ends, seconds * second_us); }

// A wish that finds no room in the queue is told again: without it nothing would try to join any more.
void rest_ended(void*) {
  if (!tell(wish_rested)) rest_for(1);
}

const char* text_of(net_trouble why) {
  if (why == net_trouble::not_found) return "the network is not found";
  return why == net_trouble::refused ? "the network refused the password" : "the network is not joined";
}

void say(net_trouble why) {
  if (why != net_trouble::none && why != said) ESP_LOGW(tag, "%s; it is tried again, more and more rarely", text_of(why));
  said = why;
}

bool set_and_join() { return esp_wifi_set_config(WIFI_IF_STA, &given) == ESP_OK && esp_wifi_connect() == ESP_OK; }

// Does what the rules answer. A step the radio refuses counts as a try that ended.
void follow(net_step step) {
  bool done = true;
  if (step == net_step::join) done = esp_wifi_connect() == ESP_OK;
  if (step == net_step::set_join) done = set_and_join();
  if (step == net_step::leave) done = esp_wifi_disconnect() == ESP_OK;
  if (step == net_step::rest) rest_for(rules.rest_s());
  if (!done) follow(rules.ended(net_trouble::other));
}

void link_ended(const void* data) {
  if (has_address.exchange(false)) ESP_LOGI(tag, "offline");
  const net_step step = rules.ended(trouble_of(static_cast<const wifi_event_sta_disconnected_t*>(data)->reason));
  say(rules.trouble());
  follow(step);
}

void heard_wish(std::int32_t id, const void* data) {
  if (id == wish_rested) return follow(rules.rested());
  given = *static_cast<const wifi_config_t*>(data);
  said  = net_trouble::none;
  esp_timer_stop(rest_ends);
  follow(rules.given());
}

void heard_radio(std::int32_t id, const void* data) {
  if (id == WIFI_EVENT_STA_START) return follow(rules.started(has_a_name(given)));
  if (id == WIFI_EVENT_STA_DISCONNECTED) link_ended(data);
}

void has_an_address() {
  rules.joined();
  has_address = rules.is_joined();
  said        = net_trouble::none;
  if (has_address) ESP_LOGI(tag, "online");
}

void heard(void*, esp_event_base_t base, std::int32_t id, void* data) {
  if (base == wishes) heard_wish(id, data);
  if (base == WIFI_EVENT) heard_radio(id, data);
  if (base == IP_EVENT) has_an_address();
}

bool listens() {
  const esp_timer_create_args_t rest{.callback = &rest_ended, .arg = nullptr, .dispatch_method = ESP_TIMER_TASK,
                                     .name = "net rests", .skip_unhandled_events = false};
  const auto to = [](esp_event_base_t base, std::int32_t id) {
    return esp_event_handler_instance_register(base, id, heard, nullptr, nullptr) == ESP_OK;
  };
  return esp_timer_create(&rest, &rest_ends) == ESP_OK && to(WIFI_EVENT, ESP_EVENT_ANY_ID) &&
         to(IP_EVENT, IP_EVENT_STA_GOT_IP) && to(wishes, ESP_EVENT_ANY_ID);
}

bool has_a_stack() {
  // Another part of the program may have made the loop of events already.
  const esp_err_t loop = esp_event_loop_create_default();
  if (esp_netif_init() == ESP_OK && (loop == ESP_OK || loop == ESP_ERR_INVALID_STATE)) return true;
  ESP_LOGE(tag, "no network stack");
  return false;
}

// Sets the kept network, if there is one.
bool sets_the_kept() {
  given = kept();
  return !has_a_name(given) || esp_wifi_set_config(WIFI_IF_STA, &given) == ESP_OK;
}

bool starts_the_radio() {
  esp_netif_create_default_wifi_sta();
  const wifi_init_config_t radio = WIFI_INIT_CONFIG_DEFAULT();
  return esp_wifi_init(&radio) == ESP_OK && listens() && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK &&
         esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK && sets_the_kept() && esp_wifi_start() == ESP_OK;
}

}  // namespace

bool start_net() {
  ESP_LOGI(tag, "the chip's own RAM before Wi-Fi: %u free, the largest piece %u",
           static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
           static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));
  // Wi-Fi's own lines name the network it joins: only its warnings are let through.
  esp_log_level_set("wifi", ESP_LOG_WARN);
  started = has_a_stack() && starts_the_radio();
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
  // Told to the wearer apart: a network that is not kept is still joined, until the next start.
  const bool is_kept = keep(network);
  ESP_LOG_LEVEL(is_kept ? ESP_LOG_INFO : ESP_LOG_ERROR, tag, "%s",
                is_kept ? "the network is kept" : "the network was not kept: it is forgotten at the next start");
  if (!tell(wish_join, &network, sizeof network)) ESP_LOGE(tag, "the network is joined at the next start only");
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

namespace {

esp_err_t on_event(esp_http_client_event_t* event) {
  if (event->event_id == HTTP_EVENT_ON_DATA)
    static_cast<session*>(event->user_data)->take(event->data, static_cast<std::size_t>(event->data_len));
  return ESP_OK;
}

// Sends the request and waits for the answer: its status, or 0 when none came.
int status_of(esp_http_client_handle_t client) {
  return esp_http_client_perform(client) == ESP_OK ? esp_http_client_get_status_code(client) : 0;
}

// How strongly the network is heard, said when no answer came: it tells a weak link from a server that is
// silent.
void say_the_signal() {
  wifi_ap_record_t network{};
  if (esp_wifi_sta_get_ap_info(&network) != ESP_OK) return;
  ESP_LOGW(tag, "no answer; the network is heard at %d dBm", network.rssi);
}

// The time as HTTP writes it, or no header at all.
void ask_for_changes_since(esp_http_client_handle_t client, std::optional<std::time_t> since) {
  constexpr const char* header = "If-Modified-Since";
  constexpr std::size_t longest = 32;
  std::tm utc{};
  char when[longest];
  if (!since || gmtime_r(&*since, &utc) == nullptr ||
      std::strftime(when, sizeof when, "%a, %d %b %Y %H:%M:%S GMT", &utc) == 0) {
    esp_http_client_delete_header(client, header);
    return;
  }
  esp_http_client_set_header(client, header, when);
}

// A client that tells the server `agent` and keeps its connection between fetches.
void* client_for(const char* url, const char* agent, session* owner) {
  esp_http_client_config_t config{};
  config.url               = url;
  config.user_agent        = agent;
  config.timeout_ms        = answer_in_ms;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.event_handler     = &on_event;
  config.user_data         = owner;
  config.keep_alive_enable = true;
  return esp_http_client_init(&config);
}

}  // namespace

void session::take(const void* piece, std::size_t bytes) {
  fits_ = fits_ && bytes <= into_.size() - came_;
  if (!fits_) return;
  std::memcpy(into_.data() + came_, piece, bytes);
  came_ += bytes;
}

void session::forget() {
  if (client_ != nullptr) esp_http_client_cleanup(static_cast<esp_http_client_handle_t>(client_));
  client_ = nullptr;
}

session::~session() { forget(); }

std::optional<std::size_t> session::ask(const char* url, std::span<std::uint8_t> into,
                                        std::optional<std::time_t> since) {
  status_ = 0;
  if (!online()) return std::nullopt;
  if (client_ == nullptr) client_ = client_for(url, agent_, this);
  const auto client = static_cast<esp_http_client_handle_t>(client_);
  if (client == nullptr || esp_http_client_set_url(client, url) != ESP_OK) return std::nullopt;
  into_ = into, came_ = 0, fits_ = true;
  ask_for_changes_since(client, since);
  status_ = status_of(client);
  ESP_LOGI(tag, "an answer of %u bytes, status %d", static_cast<unsigned>(came_), status_);
  if (status_ == 0) say_the_signal(), forget();  // the connection is of no use: the next fetch makes a new one
  return status_ == ok_status && fits_ ? std::optional{came_} : std::nullopt;
}

std::optional<std::size_t> session::get(const char* url, std::span<std::uint8_t> into,
                                        std::optional<std::time_t> since) {
  // A kept connection that the server closed meanwhile gives no answer: a new one is tried once.
  const bool was_kept = client_ != nullptr;
  auto came           = ask(url, into, since);
  if (!came && was_kept && client_ == nullptr) came = ask(url, into, since);
  return came;
}

}  // namespace board
