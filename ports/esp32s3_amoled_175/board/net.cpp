// Wi-Fi as a station, the networks it knows in ESP-IDF's key store, and its HTTP client.

#include "net.hpp"

#include "joining.hpp"
#include "networks.hpp"

#include "esp_attr.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#include <algorithm>
#include <atomic>
#include <cstring>

namespace board {
namespace {

constexpr const char* tag = "net";
constexpr int answer_in_ms = 10'000;
constexpr int ok_status    = 200;

constinit std::atomic<bool> has_address{false};
constinit bool started = false;

// The networks are kept here, in the board's NVS beside the phone's keys: Wi-Fi's own store does not fit in
// that partition, and the partition stays as it is because it holds the pairing.
constexpr const char* kept_in   = "net";
constexpr const char* known_key = "known";
// A board that kept one network has it under these two keys.
constexpr const char* one_name_key = "name";
constexpr const char* one_word_key = "word";

// The task of the events alone uses these, once Wi-Fi runs. They lie in the extra RAM: the chip's own is short.
EXT_RAM_BSS_ATTR networks nets;
EXT_RAM_BSS_ATTR std::array<wifi_ap_record_t, most_heard> records;
EXT_RAM_BSS_ATTR std::array<heard_network, most_heard> found;
EXT_RAM_BSS_ATTR told_networks telling;
constinit QueueHandle_t told = nullptr;  // room for one: a newer list replaces an older one not yet taken
constinit StaticQueue_t told_block{};
EXT_RAM_BSS_ATTR std::uint8_t told_room[sizeof(told_networks)];

bool write_the_list(nvs_handle_t store) {
  const auto known = nets.known();
  if (!known.empty()) return nvs_set_blob(store, known_key, known.data(), known.size_bytes()) == ESP_OK;
  const esp_err_t gone = nvs_erase_key(store, known_key);
  return gone == ESP_OK || gone == ESP_ERR_NVS_NOT_FOUND;
}

void erase_the_one(nvs_handle_t store) {
  nvs_erase_key(store, one_name_key);
  nvs_erase_key(store, one_word_key);
}

enum class old_keys { stay, go };

bool keep_the_known(old_keys then) {
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READWRITE, &store) != ESP_OK) return false;
  const bool kept = write_the_list(store);
  if (kept && then == old_keys::go) erase_the_one(store);
  const bool written = nvs_commit(store) == ESP_OK;
  nvs_close(store);
  return kept && written;
}

bool read_the_list(nvs_handle_t store) {
  std::array<known_network, most_known> kept{};
  std::size_t bytes = sizeof kept;
  if (nvs_get_blob(store, known_key, kept.data(), &bytes) != ESP_OK) return false;
  nets.restore(std::span{kept}.first(bytes / sizeof(known_network)));
  return true;
}

// True when there was one.
bool read_the_one(nvs_handle_t store) {
  known_network one{};
  std::size_t name_room = one.name.size(), word_room = one.word.size();
  if (nvs_get_str(store, one_name_key, one.name.data(), &name_room) != ESP_OK ||
      nvs_get_str(store, one_word_key, one.word.data(), &word_room) != ESP_OK || one.name[0] == 0)
    return false;
  nets.keep(one);
  return true;
}

void read_the_known() {
  // Wi-Fi may be the first part to read what the board keeps: nothing can be opened before this.
  if (nvs_flash_init() != ESP_OK) return;
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READONLY, &store) != ESP_OK) return;
  const bool listed = read_the_list(store);
  const bool moves  = !listed && read_the_one(store);
  nvs_close(store);
  // The old keys stay until the list changes, so that a board set back to its program of before is online too.
  const bool moved = moves && keep_the_known(old_keys::stay);
  ESP_LOGI(tag, "%u networks known%s", static_cast<unsigned>(nets.known().size()),
           listed ? ", from the list" : moved ? ", moved into the list" : "");
}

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
enum wish : std::int32_t { wish_join, wish_rested, wish_look, wish_forget };
constexpr TickType_t longest_tell = pdMS_TO_TICKS(100);
constexpr std::uint64_t second_us = 1'000'000;

// A network to join. `told_name` is for one that no look has found yet: it is kept at once.
struct join_wish {
  std::uint32_t id;
  net_name told_name;
  net_word word;
};

constinit joining rules{};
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

void publish() {
  nets.tell(telling, rules.is_joined(), rules.is_joining());
  telling.looking = rules.is_looking();
  xQueueOverwrite(told, &telling);
}


bool begins_a_look() { return esp_wifi_scan_start(nullptr, false) == ESP_OK; }

// Wi-Fi's fields hold a name of 32 bytes and a password of 64 without the closing zero. A network with a password
// is joined only as one: an open one that bears its name is not it.
bool set_and_join(const known_network& one) {
  wifi_config_t to{};
  std::memcpy(to.sta.ssid, one.name.data(), sizeof to.sta.ssid);
  std::memcpy(to.sta.password, one.word.data(), sizeof to.sta.password);
  to.sta.owe_enabled        = one.word[0] == 0;
  to.sta.threshold.authmode = one.word[0] == 0 ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
  return esp_wifi_set_config(WIFI_IF_STA, &to) == ESP_OK && esp_wifi_connect() == ESP_OK;
}

// What the rules want when the radio took a step, or refused it: a refused one counts as a try that ended.
net_step after(bool taken) { return taken ? net_step::nothing : rules.ended(net_trouble::other); }

// The strongest known network that the last look found. With none the try ends here.
net_step join_the_best() {
  const auto best = nets.pick();
  if (!best) {
    const net_step next = rules.ended(net_trouble::not_found);
    say(net_trouble::not_found);
    return next;
  }
  return after(set_and_join(*best));
}

net_step join_the_given() {
  const auto one = nets.take_the_given();
  return after(one && set_and_join(*one));
}

// Does one step, and says what the rules want after it.
net_step take(net_step step) {
  switch (step) {
    case net_step::join: return join_the_best();
    case net_step::set_join: return join_the_given();
    case net_step::leave: return after(esp_wifi_disconnect() == ESP_OK);
    case net_step::look: return begins_a_look() ? net_step::nothing : rules.looked();
    case net_step::rest: rest_for(rules.rest_s()); break;
    case net_step::nothing: break;
  }
  return net_step::nothing;
}

void follow(net_step step) {
  while (step != net_step::nothing) step = take(step);
  publish();
}

void link_ended(const void* data) {
  if (has_address.exchange(false)) ESP_LOGI(tag, "offline");
  const net_trouble why = trouble_of(static_cast<const wifi_event_sta_disconnected_t*>(data)->reason);
  if (rules.is_joining()) nets.failed(why);
  rules.knows(!nets.known().empty());  // one that was given and failed is not known
  const net_step step = rules.ended(why);
  say(rules.trouble());
  follow(step);
}

void keep_what_changed() {
  if (!keep_the_known(old_keys::go)) ESP_LOGE(tag, "the networks were not kept: the change is lost at the next start");
  ESP_LOGI(tag, "kept; stack never used: %u bytes", static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
}

void join_what_was_told(const join_wish& wish) {
  const auto name = wish.id == 0 ? std::optional{wish.told_name} : nets.name_of(wish.id);
  if (!name) return;
  if (wish.id == 0) nets.keep({*name, wish.word}), keep_what_changed();
  if (!nets.give(*name, wish.word)) return publish();
  said = net_trouble::none;
  esp_timer_stop(rest_ends);
  follow(rules.given());
}

void forget_what_was_told(std::uint32_t id) {
  const auto name = nets.name_of(id);
  if (!name) return;
  const bool waits = nets.is_asked(*name), is_on = nets.is_target(*name);
  if (!nets.drop(*name)) return;
  keep_what_changed();
  if (waits) rules.took_back();
  rules.knows(!nets.known().empty() || nets.has_given());
  follow(is_on ? rules.gave_up() : net_step::nothing);
}

void heard_wish(std::int32_t id, const void* data) {
  if (id == wish_rested) follow(rules.rested());
  if (id == wish_look) esp_timer_stop(rest_ends), follow(rules.asked_to_look());
  if (id == wish_join) join_what_was_told(*static_cast<const join_wish*>(data));
  if (id == wish_forget) forget_what_was_told(*static_cast<const std::uint32_t*>(data));
}

net_lock lock_of(wifi_auth_mode_t mode) {
  // WPA2 or newer: what set_and_join asks for.
  constexpr std::array with_a_word{WIFI_AUTH_WPA2_PSK, WIFI_AUTH_WPA_WPA2_PSK, WIFI_AUTH_WPA3_PSK,
                                   WIFI_AUTH_WPA2_WPA3_PSK};
  if (mode == WIFI_AUTH_OPEN || mode == WIFI_AUTH_OWE) return net_lock::open;
  return std::ranges::contains(with_a_word, mode) ? net_lock::word : net_lock::other;
}

heard_network heard_of(const wifi_ap_record_t& record) {
  heard_network one{.name = {}, .dbm = record.rssi, .lock = lock_of(record.authmode), .channel = record.primary};
  std::memcpy(one.name.data(), record.ssid, one.name.size() - 1);
  return one;
}

void take_the_look() {
  std::uint16_t count = records.size();
  if (esp_wifi_scan_get_ap_records(&count, records.data()) != ESP_OK) count = 0;
  std::ranges::transform(std::span{records}.first(count), found.begin(), heard_of);
  nets.hears(std::span{found}.first(count));
  ESP_LOGI(tag, "a look: %u heard; stack never used: %u bytes; the chip's own RAM: %u free, once %u",
           static_cast<unsigned>(count), static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
           static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
           static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
  follow(rules.looked());
}

void heard_radio(std::int32_t id, const void* data) {
  if (id == WIFI_EVENT_STA_START) follow(rules.started(!nets.known().empty()));
  if (id == WIFI_EVENT_STA_DISCONNECTED) link_ended(data);
  if (id == WIFI_EVENT_SCAN_DONE) take_the_look();
}

void has_an_address() {
  const net_step then = rules.joined();
  has_address = rules.is_joined();
  if (!has_address) return;
  said = net_trouble::none;
  ESP_LOGI(tag, "online");
  if (nets.joined()) keep_what_changed();
  rules.knows(!nets.known().empty());
  follow(then);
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

bool starts_the_radio() {
  read_the_known();
  told = xQueueCreateStatic(1, sizeof(told_networks), told_room, &told_block);
  esp_netif_create_default_wifi_sta();
  const wifi_init_config_t radio = WIFI_INIT_CONFIG_DEFAULT();
  return esp_wifi_init(&radio) == ESP_OK && listens() && esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK &&
         esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK && esp_wifi_start() == ESP_OK;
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

namespace {

void want(wish what, const void* with = nullptr, std::size_t bytes = 0) {
  if (!started || !tell(what, with, bytes)) ESP_LOGE(tag, "Wi-Fi does not run: a wish is lost");
}

}  // namespace

void join(const char* name, const char* password) {
  join_wish wish{};
  put(name, wish.told_name);
  put(password, wish.word);
  want(wish_join, &wish, sizeof wish);
}

void join(std::uint32_t id, const char* password) {
  if (id == 0) return;  // no network has it
  join_wish wish{.id = id, .told_name = {}, .word = {}};
  put(password, wish.word);
  want(wish_join, &wish, sizeof wish);
}

void forget_network(std::uint32_t id) { want(wish_forget, &id, sizeof id); }

void look_for_networks() { want(wish_look); }

bool take_the_networks(told_networks& into) { return told != nullptr && xQueueReceive(told, &into, 0) == pdTRUE; }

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

struct long_answer {
  void (*take)(void* to, std::string_view piece);
  void* to;
};

// The pages that send a request on, or say why there is no answer, are none of it.
esp_err_t on_a_piece(esp_http_client_event_t* event) {
  if (event->event_id != HTTP_EVENT_ON_DATA || esp_http_client_get_status_code(event->client) != ok_status)
    return ESP_OK;
  const auto* const answer = static_cast<const long_answer*>(event->user_data);
  answer->take(answer->to, {static_cast<const char*>(event->data), static_cast<std::size_t>(event->data_len)});
  return ESP_OK;
}

// A request names the whole address in its first line, and an answer may name another as long.
constexpr int longest_header = 2048;

// The client's errors name the address, so it says nothing while one of these lives.
class no_word_of_the_client {
  static constexpr const char* client = "HTTP_CLIENT";
  esp_log_level_t before_             = esp_log_level_get(client);

 public:
  no_word_of_the_client() { esp_log_level_set(client, ESP_LOG_NONE); }
  no_word_of_the_client(const no_word_of_the_client&)            = delete;
  no_word_of_the_client& operator=(const no_word_of_the_client&) = delete;
  ~no_word_of_the_client() { esp_log_level_set(client, before_); }
};

}  // namespace

int fetch_long(const char* url, void (*take)(void* to, std::string_view piece), void* to) {
  if (!online()) return 0;
  const no_word_of_the_client quiet;
  long_answer answer{take, to};
  esp_http_client_config_t config{};
  config.url               = url;
  config.timeout_ms        = answer_in_ms;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.event_handler     = &on_a_piece;
  config.user_data         = &answer;
  config.buffer_size       = longest_header;
  config.buffer_size_tx    = longest_header;
  const esp_http_client_handle_t client = esp_http_client_init(&config);
  if (client == nullptr) return 0;
  const bool answered = esp_http_client_perform(client) == ESP_OK;
  const int status    = answered ? esp_http_client_get_status_code(client) : 0;
  const bool whole    = answered && esp_http_client_is_complete_data_received(client);
  esp_http_client_cleanup(client);
  ESP_LOGI(tag, "a long answer: status %d, %s", status, whole ? "whole" : "cut");
  return whole ? status : 0;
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

// The mark as a header, or no header at all: for none, and for one too long to be a mark.
void ask_unless_marked(esp_http_client_handle_t client, std::string_view unless) {
  constexpr const char* header  = "If-None-Match";
  constexpr std::size_t longest = 80;
  char mark[longest];
  if (unless.empty() || unless.size() >= sizeof mark) {
    esp_http_client_delete_header(client, header);
    return;
  }
  std::memcpy(mark, unless.data(), unless.size());
  mark[unless.size()] = 0;
  esp_http_client_set_header(client, header, mark);
}

// The body of the request, which the client reads while it sends, or none. A public service asks a program that
// many people run to name itself in X-Client-Id too.
void send_along(esp_http_client_handle_t client, std::string_view json, const char* agent) {
  const bool sends = !json.empty();
  esp_http_client_set_method(client, sends ? HTTP_METHOD_POST : HTTP_METHOD_GET);
  esp_http_client_set_post_field(client, sends ? json.data() : nullptr, static_cast<int>(json.size()));
  if (!sends) return;
  esp_http_client_set_header(client, "Content-Type", "application/json");
  esp_http_client_set_header(client, "X-Client-Id", agent);
}

// A client that tells the server `agent` and keeps its connection between fetches.
void* client_for(const char* url, const char* agent, session* owner) {
  esp_http_client_config_t config{};
  config.url                   = url;
  config.user_agent            = agent;
  config.timeout_ms            = answer_in_ms;
  config.crt_bundle_attach     = esp_crt_bundle_attach;
  config.event_handler         = &on_event;
  config.user_data             = owner;
  config.keep_alive_enable     = true;
  config.disable_auto_redirect = true;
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

std::optional<std::size_t> session::ask(const char* url, std::span<std::uint8_t> into, std::string_view unless,
                                        std::string_view json) {
  status_ = 0;
  if (!online()) return std::nullopt;
  if (client_ == nullptr) client_ = client_for(url, agent_, this);
  const auto client = static_cast<esp_http_client_handle_t>(client_);
  if (client == nullptr || esp_http_client_set_url(client, url) != ESP_OK) return std::nullopt;
  into_ = into, came_ = 0, fits_ = true;
  ask_unless_marked(client, unless);
  send_along(client, json, agent_);
  status_ = status_of(client);
  ESP_LOGI(tag, "an answer of %u bytes, status %d", static_cast<unsigned>(came_), status_);
  if (status_ == 0) say_the_signal(), forget();  // the connection is of no use: the next fetch makes a new one
  return status_ == ok_status && fits_ ? std::optional{came_} : std::nullopt;
}

std::optional<std::size_t> session::ask_again_if_closed(const char* url, std::span<std::uint8_t> into,
                                                        std::string_view unless, std::string_view json) {
  // A kept connection that the server closed meanwhile gives no answer: a new one is tried once.
  const bool was_kept = client_ != nullptr;
  auto came           = ask(url, into, unless, json);
  if (!came && was_kept && client_ == nullptr) came = ask(url, into, unless, json);
  return came;
}

std::optional<std::size_t> session::get(const char* url, std::span<std::uint8_t> into, std::string_view unless) {
  return ask_again_if_closed(url, into, unless, {});
}

std::optional<std::size_t> session::post(const char* url, std::string_view json, std::span<std::uint8_t> into) {
  return ask_again_if_closed(url, into, {}, json);
}

}  // namespace board
