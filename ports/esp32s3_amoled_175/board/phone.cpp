#include "phone.hpp"

#include "ancs.hpp"
#include "clock.hpp"

#include <esp_log.h>
#include <esp_random.h>
#include <host/ble_hs.h>
#include <nimble/nimble_port.h>
#include <nimble/nimble_port_freertos.h>
#include <nvs_flash.h>
#include <services/gap/ble_svc_gap.h>
#include <services/gatt/ble_svc_gatt.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <ctime>

extern "C" void ble_store_config_init();

namespace board {
namespace {

constexpr const char* tag  = "phone";
constexpr const char* name = "ReflectWatch";

// Apple's Notification Center Service: an advertisement that asks for it is listed in the iPhone's settings.
constexpr ble_uuid128_t ancs = {
  .u     = {BLE_UUID_TYPE_128},
  .value = {0xd0, 0x00, 0x2d, 0x12, 0x1e, 0x4b, 0x0f, 0xa4, 0x99, 0x4e, 0xce, 0xb5, 0x31, 0xf4, 0x05, 0x79},
};
constexpr ble_uuid16_t time_service        = BLE_UUID16_INIT(0x1805);
constexpr ble_uuid16_t current_time        = BLE_UUID16_INIT(0x2a2b);
constexpr std::uint8_t address[6]          = {0x01, 0x57, 0x41, 0x54, 0x43, 0xc0};  // static: the pairing is kept by it
constexpr std::uint32_t passkeys           = 1'000'000;
constexpr std::size_t current_time_bytes   = 7;  // year (2), month, day, hour, minute, second

constexpr std::uint32_t no_code = passkeys;
std::atomic<std::uint32_t> code{no_code};
std::uint16_t time_handle = 0;

// Whether the link that stands showed a code, so that the console says which a link is: a new
// pairing, or a phone that came back with the keys it has.
bool code_shown = false;

// The connection that stands, for phone_forget(), and none.
std::atomic<std::uint16_t> linked{BLE_HS_CONN_HANDLE_NONE};

// Whether the wearer wants a link, and the connection that stands from its first moment on, paired or not.
std::atomic<bool> wanted{true};
std::atomic<std::uint16_t> connected{BLE_HS_CONN_HANDLE_NONE};

// Whether the link was paired with the code the watch showed, and its keys are kept. A phone that
// pairs without the code ("just works") has an encrypted link too, and is no phone of the wearer's.
bool paired_with_the_code(std::uint16_t connection) {
  ble_gap_conn_desc link;
  if (ble_gap_conn_find(connection, &link) != 0) return false;
  const auto& sec = link.sec_state;
  ESP_LOGI(tag, "link: encrypted %d, authenticated %d, bonded %d", sec.encrypted, sec.authenticated, sec.bonded);
  return sec.encrypted && sec.authenticated && sec.bonded;
}

void advertise();

void set_the_clock(const os_mbuf* from) {
  std::uint8_t t[current_time_bytes];
  if (os_mbuf_copydata(from, 0, sizeof t, t) != 0) return;
  std::tm local{};
  local.tm_year = (t[0] | t[1] << 8) - 1900;
  local.tm_mon  = t[2] - 1;
  local.tm_mday = t[3];
  local.tm_hour = t[4];
  local.tm_min  = t[5];
  local.tm_sec  = t[6];
  told_local(std::chrono::seconds{std::mktime(&local)});  // no time zone is set on the board: nothing is shifted
  ESP_LOGI(tag, "time from the iPhone: %02u:%02u:%02u", t[4], t[5], t[6]);
}

int time_read(std::uint16_t, const ble_gatt_error* error, ble_gatt_attr* attr, void*) {
  if (error->status == 0 && attr != nullptr) set_the_clock(attr->om);
  return 0;
}

int found_time(std::uint16_t connection, const ble_gatt_error* error, const ble_gatt_chr* chr, void*) {
  if (error->status != 0 || chr == nullptr) {
    ancs::start(connection);  // one discovery at a time: the notifications after the time
    return 0;
  }
  time_handle = chr->val_handle;
  ble_gattc_read(connection, time_handle, time_read, nullptr);
  // The iPhone tells a change of its time or zone. The descriptor that asks for it follows the value.
  static constexpr std::uint8_t on[2] = {1, 0};
  ble_gattc_write_flat(connection, time_handle + 1, on, sizeof on, nullptr, nullptr);
  return 0;
}

int found_service(std::uint16_t connection, const ble_gatt_error* error, const ble_gatt_svc* service, void*) {
  if (error->status != 0 || service == nullptr) return 0;
  ble_gattc_disc_chrs_by_uuid(connection, service->start_handle, service->end_handle, &current_time.u, found_time,
                              nullptr);
  return 0;
}

int event(ble_gap_event* e, void*) {
  switch (e->type) {
    case BLE_GAP_EVENT_CONNECT:
      if (e->connect.status != 0) {
        advertise();
        break;
      }
      connected = e->connect.conn_handle;
      if (wanted) ble_gap_security_initiate(e->connect.conn_handle);
      else ble_gap_terminate(e->connect.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
      break;
    case BLE_GAP_EVENT_DISCONNECT:
      linked      = BLE_HS_CONN_HANDLE_NONE;
      connected   = BLE_HS_CONN_HANDLE_NONE;
      code_shown  = false;
      time_handle = 0;
      ancs::stop();
      code        = no_code;
      advertise();
      break;
    case BLE_GAP_EVENT_PASSKEY_ACTION:
      if (e->passkey.params.action == BLE_SM_IOACT_DISP) {
        ble_sm_io io{};
        io.action  = BLE_SM_IOACT_DISP;
        io.passkey = esp_random() % passkeys;
        code       = io.passkey;
        code_shown = true;
        ble_sm_inject_io(e->passkey.conn_handle, &io);
      }
      break;
    case BLE_GAP_EVENT_ENC_CHANGE:
      code = no_code;
      if (e->enc_change.status != 0) {
        ESP_LOGW(tag, "no encryption, status %d", e->enc_change.status);
        break;
      }
      if (!paired_with_the_code(e->enc_change.conn_handle)) {
        ESP_LOGW(tag, "a link that was not paired with the code: ended");
        ble_gap_terminate(e->enc_change.conn_handle, BLE_ERR_AUTH_FAIL);
        break;
      }
      linked = e->enc_change.conn_handle;
      ESP_LOGI(tag, "%s", code_shown ? "paired with the code" : "reconnected with kept keys");
      ble_gattc_disc_svc_by_uuid(e->enc_change.conn_handle, &time_service.u, found_service, nullptr);
      break;
    case BLE_GAP_EVENT_NOTIFY_RX:
      if (e->notify_rx.attr_handle == time_handle)
        set_the_clock(e->notify_rx.om);
      else
        ancs::received(e->notify_rx.attr_handle, e->notify_rx.om);
      break;
    case BLE_GAP_EVENT_REPEAT_PAIRING:
      // The keys of a phone are given up only by the wearer, on the watch (phone_forget): a
      // device that says it is that phone and asks to pair anew is refused.
      ESP_LOGW(tag, "a paired phone asked to pair anew: refused");
      return BLE_GAP_REPEAT_PAIRING_IGNORE;
    default:
      break;
  }
  return 0;
}

void advertise() {
  if (!wanted || ble_gap_adv_active() != 0) return;
  ble_hs_adv_fields fields{};
  fields.flags            = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
  fields.sol_uuids128     = &ancs;
  fields.sol_num_uuids128 = 1;
  ble_hs_adv_fields response{};
  response.name             = reinterpret_cast<const std::uint8_t*>(name);
  response.name_len         = __builtin_strlen(name);
  response.name_is_complete = 1;
  ble_gap_adv_params params{};
  params.conn_mode = BLE_GAP_CONN_MODE_UND;
  params.disc_mode = BLE_GAP_DISC_MODE_GEN;
  if (ble_gap_adv_set_fields(&fields) != 0 || ble_gap_adv_rsp_set_fields(&response) != 0 ||
      ble_gap_adv_start(BLE_OWN_ADDR_RANDOM, nullptr, BLE_HS_FOREVER, &params, event, nullptr) != 0)
    ESP_LOGE(tag, "could not advertise");
}

void synced() {
  ble_hs_id_set_rnd(address);
  advertise();
}

void host(void*) {
  nimble_port_run();
  nimble_port_freertos_deinit();
}

}  // namespace

std::optional<std::uint32_t> phone_pairing_code() {
  const std::uint32_t shown = code;
  if (shown == no_code) return std::nullopt;
  return shown;
}

void let_the_phone_in(bool in) {
  if (wanted.exchange(in) == in || ble_hs_synced() == 0) return;
  ESP_LOGI(tag, "the link is %s", in ? "on" : "off");
  const std::uint16_t connection = connected;
  if (in) {
    if (connection == BLE_HS_CONN_HANDLE_NONE) advertise();
    return;
  }
  ble_gap_adv_stop();
  if (connection != BLE_HS_CONN_HANDLE_NONE) ble_gap_terminate(connection, BLE_ERR_REM_USER_CONN_TERM);
}

void phone_forget() {
  const std::uint16_t connection = linked;
  if (connection != BLE_HS_CONN_HANDLE_NONE) ble_gap_terminate(connection, BLE_ERR_REM_USER_CONN_TERM);
  if (ble_store_clear() != 0) ESP_LOGE(tag, "could not forget the phone");
  ESP_LOGI(tag, "the phone is forgotten");
}

bool start_phone() {
  if (nvs_flash_init() != ESP_OK || nimble_port_init() != ESP_OK) {
    ESP_LOGE(tag, "no Bluetooth");
    return false;
  }
  ble_hs_cfg.sync_cb         = synced;
  ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
  ble_hs_cfg.sm_io_cap       = BLE_SM_IO_CAP_DISP_ONLY;
  ble_hs_cfg.sm_bonding      = 1;
  ble_hs_cfg.sm_mitm         = 1;
  ble_hs_cfg.sm_sc           = 1;
  ble_hs_cfg.sm_our_key_dist = ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
  ble_svc_gap_init();
  ble_svc_gatt_init();
  ble_svc_gap_device_name_set(name);
  ble_store_config_init();
  nimble_port_freertos_init(host);
  return true;
}

}  // namespace board
