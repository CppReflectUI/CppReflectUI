#include "ancs.hpp"

#include "phone.hpp"

#include <esp_log.h>
#include <nimble/nimble_port.h>

#include <cstring>
#include <mutex>

namespace board {
namespace {

constexpr const char* tag = "ancs";

constexpr ble_uuid128_t uuid(const std::uint8_t (&v)[16]) {
  ble_uuid128_t u{.u = {BLE_UUID_TYPE_128}, .value = {}};
  for (int i = 0; i < 16; ++i) u.value[i] = v[i];
  return u;
}

// The service and its characteristics, as Apple's specification names them, least significant byte first.
constexpr ble_uuid128_t service_id = uuid({0xd0, 0x00, 0x2d, 0x12, 0x1e, 0x4b, 0x0f, 0xa4, 0x99, 0x4e, 0xce, 0xb5,
                                           0x31, 0xf4, 0x05, 0x79});
constexpr ble_uuid128_t source_id  = uuid({0xbd, 0x1d, 0xa2, 0x99, 0xe6, 0x25, 0x58, 0x8c, 0xd9, 0x42, 0x01, 0x63,
                                           0x0d, 0x12, 0xbf, 0x9f});
constexpr ble_uuid128_t control_id = uuid({0xd9, 0xd9, 0xaa, 0xfd, 0xbd, 0x9b, 0x21, 0x98, 0xa8, 0x49, 0xe1, 0x45,
                                           0xf3, 0xd8, 0xd1, 0x69});
constexpr ble_uuid128_t data_id    = uuid({0xfb, 0x7b, 0x7c, 0xce, 0x6a, 0xb3, 0x44, 0xbe, 0xb5, 0x4b, 0xd6, 0x24,
                                           0xe9, 0xc6, 0xea, 0x22});

enum : std::uint8_t { added = 0, removed = 2 };                // the events of the source
constexpr std::uint8_t already_there    = 1 << 2;              // the flag of a notification from before we asked
constexpr std::uint8_t get_attributes   = 0;                   // the commands of the control point
constexpr std::uint8_t get_app_attributes = 1;
constexpr std::uint8_t app_identifier   = 0;                   // the attribute of a notification; the name of an app is attribute 0 too
constexpr std::uint8_t app_name         = 0;
constexpr std::uint8_t perform_action   = 2;
constexpr std::uint8_t negative_action  = 1;
constexpr std::uint8_t title_attribute  = 1;
constexpr std::uint8_t text_attribute   = 3;
constexpr std::size_t source_bytes      = 8;                   // event, flags, category, count, id (4)
constexpr std::size_t reply_head        = 5;                   // command, id (4)
constexpr std::size_t attribute_head    = 3;                   // id, length (2)
constexpr std::uint32_t app_wait_ms     = 1500;                // the phone does not name the app by now: show it without
constexpr std::uint32_t quiet_ms        = 1000;                // no more old ones for this long: show the newest
constexpr std::size_t reply_bytes =
  reply_head + 3 * attribute_head + phone_appid_bytes + phone_title_bytes + phone_text_bytes;

std::uint16_t connection_of = BLE_HS_CONN_HANDLE_NONE;
std::uint16_t source = 0, control = 0, data = 0, end_of_service = 0;

std::uint8_t reply[reply_bytes];
std::size_t reply_length = 0;

struct wanted {
  std::uint32_t id = 0;
  std::uint8_t category = 0;
};
wanted asked;            // whose attributes are on their way
phone_message partial;   // what the phone has told of it, until the app has a name
char app_id[phone_appid_bytes + 1];
bool asking_for_app = false;
wanted newest_old;       // the newest of those from before, until no more come
ble_npl_callout settled;
ble_npl_callout app_wait;
bool callout_made = false;

std::mutex lock;         // guards `shown`, which the watch's task reads
phone_message shown;

std::uint32_t id_at(const std::uint8_t* from) {
  return static_cast<std::uint32_t>(from[0]) | static_cast<std::uint32_t>(from[1]) << 8 |
         static_cast<std::uint32_t>(from[2]) << 16 | static_cast<std::uint32_t>(from[3]) << 24;
}

void put_id(std::uint8_t* to, std::uint32_t id) {
  for (int i = 0; i < 4; ++i) to[i] = static_cast<std::uint8_t>(id >> (8 * i));
}

void write_control(const std::uint8_t* command, std::size_t length) {
  if (control == 0) return;
  const int rc = ble_gattc_write_flat(connection_of, control, command, length, nullptr, nullptr);
  if (rc != 0) ESP_LOGW(tag, "a command was not sent, rc=%d", rc);
}

void ask(wanted about) {
  asked          = about;
  reply_length   = 0;
  asking_for_app = false;
  std::uint8_t command[] = {get_attributes, 0, 0, 0, 0, app_identifier, title_attribute, phone_title_bytes, 0,
                            text_attribute, phone_text_bytes, 0};
  put_id(command + 1, about.id);
  write_control(command, sizeof command);
}

// The attribute at `at` into `to`, or false if the reply does not hold it whole yet.
template <std::size_t Size>
bool attribute(std::size_t& at, char (&to)[Size]) {
  if (at + attribute_head > reply_length) return false;
  const std::size_t length = reply[at + 1] | reply[at + 2] << 8;
  at += attribute_head;
  if (at + length > reply_length) return false;
  const std::size_t kept = length < Size - 1 ? length : Size - 1;
  std::memcpy(to, reply + at, kept);
  to[kept] = 0;
  at += length;
  return true;
}

void publish(phone_message m) {
  const std::lock_guard held{lock};
  m.sequence = shown.sequence + 1;
  shown      = m;
}

// The notification is shown when the phone has named its app, or without the name when it does not.
void show_it(phone_message m) {
  ble_npl_callout_stop(&app_wait);
  asking_for_app = false;
  reply_length   = 0;
  ESP_LOGI(tag, "shown: category %u, app %zu, title %zu, text %zu bytes", static_cast<unsigned>(m.category),
           std::strlen(m.app), std::strlen(m.title), std::strlen(m.text));
  publish(m);
}

void app_not_named(ble_npl_event*) {
  if (asking_for_app) show_it(partial);
}

// Asks the phone for the name of the app, whose identifier is in `app_id`: the notification is shown with it.
void ask_for_app() {
  if (*app_id == 0) return show_it(partial);
  std::uint8_t command[2 + phone_appid_bytes + 1 + 1];
  std::size_t length = 0;
  command[length++]  = get_app_attributes;
  for (const char* c = app_id; *c != 0; ++c) command[length++] = static_cast<std::uint8_t>(*c);
  command[length++] = 0;
  command[length++] = app_name;
  reply_length      = 0;
  asking_for_app    = true;
  write_control(command, length);
  ble_npl_callout_reset(&app_wait, ble_npl_time_ms_to_ticks32(app_wait_ms));
}

// The name of the app, from the reply to the question: the command, the identifier and its end, then the
// attribute (id, length, text).
void app_named() {
  std::size_t at = 1;
  while (at < reply_length && reply[at] != 0) ++at;
  ++at;
  if (!attribute(at, partial.app)) return;  // more is on its way
  show_it(partial);
}

void old_ones_are_in(ble_npl_event*) { ask(newest_old); }

void gone(std::uint32_t id) {
  const std::lock_guard held{lock};
  if (!shown.there || shown.id != id) return;
  shown.there = false;
  ++shown.sequence;
}

void source_told(const std::uint8_t* n) {
  const std::uint32_t id = id_at(n + 4);
  if (n[0] == removed) return gone(id);
  if (n[0] != added) return;
  ESP_LOGI(tag, "a notification, category %u", n[2]);
  if ((n[1] & already_there) == 0) return ask({id, n[2]});
  newest_old = {id, n[2]};
  ble_npl_callout_reset(&settled, ble_npl_time_ms_to_ticks32(quiet_ms));
}

void reply_told(const os_mbuf* from) {
  const std::size_t length = OS_MBUF_PKTLEN(from);
  if (reply_length + length > sizeof reply) return;
  os_mbuf_copydata(from, 0, static_cast<int>(length), reply + reply_length);
  reply_length += length;
  if (asking_for_app) return app_named();
  if (reply_length < reply_head || reply[0] != get_attributes || id_at(reply + 1) != asked.id) return;
  phone_message m{.there = true, .id = asked.id, .category = asked.category};
  std::size_t at = reply_head;
  if (!attribute(at, app_id) || !attribute(at, m.title) || !attribute(at, m.text)) return;  // more is on its way
  partial = m;
  ask_for_app();
}

int subscribed(std::uint16_t, const ble_gatt_error* error, ble_gatt_attr*, void*) {
  ESP_LOGI(tag, "subscribed, status=%d", error->status);
  return 0;
}

void subscribe(std::uint16_t value, ble_gatt_attr_fn* then) {
  static constexpr std::uint8_t on[2] = {1, 0};  // the descriptor that asks follows the value
  const int rc = ble_gattc_write_flat(connection_of, value + 1, on, sizeof on, then, nullptr);
  if (rc != 0) ESP_LOGW(tag, "could not subscribe, rc=%d", rc);
}

// The data source first: the phone may answer as soon as the notification source is heard.
int data_subscribed(std::uint16_t c, const ble_gatt_error* error, ble_gatt_attr* a, void* arg) {
  subscribed(c, error, a, arg);
  if (error->status == 0) subscribe(source, subscribed);
  return 0;
}

void keep(const ble_gatt_chr& chr) {
  if (ble_uuid_cmp(&chr.uuid.u, &source_id.u) == 0) source = chr.val_handle;
  if (ble_uuid_cmp(&chr.uuid.u, &control_id.u) == 0) control = chr.val_handle;
  if (ble_uuid_cmp(&chr.uuid.u, &data_id.u) == 0) data = chr.val_handle;
}

int found_characteristic(std::uint16_t, const ble_gatt_error* error, const ble_gatt_chr* chr, void*) {
  if (error->status == 0 && chr != nullptr) {
    keep(*chr);
    return 0;
  }
  ESP_LOGI(tag, "characteristics: source %d, control %d, data %d", source != 0, control != 0, data != 0);
  if (source != 0 && control != 0 && data != 0) subscribe(data, data_subscribed);
  return 0;
}

int found_service(std::uint16_t c, const ble_gatt_error* error, const ble_gatt_svc* found, void*) {
  if (error->status == 0 && found != nullptr) {
    end_of_service = found->end_handle;
    const int rc = ble_gattc_disc_all_chrs(c, found->start_handle, found->end_handle, found_characteristic, nullptr);
    if (rc != 0) ESP_LOGW(tag, "no characteristics, rc=%d", rc);
  } else if (end_of_service == 0) {
    ESP_LOGW(tag, "the phone offers no notification service, status=%d", error->status);
  }
  return 0;
}

}  // namespace

namespace ancs {

void start(std::uint16_t connection) {
  if (!callout_made) {
    ble_npl_callout_init(&settled, nimble_port_get_dflt_eventq(), old_ones_are_in, nullptr);
    ble_npl_callout_init(&app_wait, nimble_port_get_dflt_eventq(), app_not_named, nullptr);
    callout_made = true;
  }
  stop();
  connection_of = connection;
  const int rc  = ble_gattc_disc_svc_by_uuid(connection, &service_id.u, found_service, nullptr);
  if (rc != 0) ESP_LOGW(tag, "cannot look for the service, rc=%d", rc);
}

void received(std::uint16_t handle, const os_mbuf* from) {
  if (handle == data) return reply_told(from);
  if (handle != source) return;
  std::uint8_t n[source_bytes];
  if (os_mbuf_copydata(from, 0, sizeof n, n) == 0) source_told(n);
}

void stop() {
  if (callout_made) ble_npl_callout_stop(&settled);
  if (callout_made) ble_npl_callout_stop(&app_wait);
  source = control = data = end_of_service = 0;
  reply_length = 0;
}

}  // namespace ancs

phone_message phone_newest_message() {
  const std::lock_guard held{lock};
  return shown;
}

void phone_dismiss_message() {
  std::uint32_t id;
  {
    const std::lock_guard held{lock};
    if (!shown.there) return;
    id = shown.id;
  }
  std::uint8_t command[] = {perform_action, 0, 0, 0, 0, negative_action};
  put_id(command + 1, id);
  write_control(command, sizeof command);
}

}  // namespace board
