#include "power.hpp"

#include "power_state.hpp"

#include "driver/i2c_master.h"
#include "esp_log.h"

namespace board {
namespace {

constexpr const char* tag         = "power";
constexpr std::uint16_t chip_at   = 0x34;
constexpr std::uint32_t bus_hz    = 100'000;
constexpr int bus_wait_ms         = 50;
constexpr std::uint8_t status_at  = 0x00;  // two registers, one after the other
constexpr std::uint8_t kind_at    = 0x03;
constexpr std::uint8_t kind       = 0x4A;  // an AXP2101
constexpr std::uint8_t percent_at = 0xA4;
constexpr std::uint8_t switches_at = 0x10;
constexpr std::uint8_t charge_current_at = 0x62;
constexpr std::uint8_t charge_voltage_at = 0x64;

constinit i2c_master_dev_handle_t chip = nullptr;

std::optional<std::uint8_t> read(std::uint8_t at) {
  std::uint8_t value = 0;
  if (i2c_master_transmit_receive(chip, &at, 1, &value, 1, bus_wait_ms) != ESP_OK) return std::nullopt;
  return value;
}

// Writes the low bits of a register that `mask` names, leaves the others as they are, and reads what stands there.
bool set(std::uint8_t at, std::uint8_t mask, std::uint8_t value) {
  const auto before = read(at);
  if (!before) return false;
  const std::uint8_t line[]{at, with_bits(*before, mask, value)};
  if (i2c_master_transmit(chip, line, sizeof line, bus_wait_ms) != ESP_OK) return false;
  const auto after = read(at);
  ESP_LOGI(tag, "register 0x%02x: 0x%02x before, 0x%02x now", at, *before, after.value_or(0));
  return after == line[1];
}

// The chip forgets its limits when it loses its power, so they are written at every start.
bool limit_the_charge() {
  return set(charge_current_at, charge_current_bits, charge_at_300_ma) &&
         set(charge_voltage_at, charge_voltage_bits, charge_to_4_2_v);
}

}  // namespace

bool start_power() {
  i2c_master_bus_handle_t bus = nullptr;
  if (i2c_master_get_bus_handle(I2C_NUM_0, &bus) != ESP_OK) return false;
  i2c_device_config_t config{};
  config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  config.device_address  = chip_at;
  config.scl_speed_hz    = bus_hz;
  if (i2c_master_bus_add_device(bus, &config, &chip) != ESP_OK) return false;
  const auto found = read(kind_at);
  if (found != kind) {
    ESP_LOGW(tag, "no power chip: its kind reads as %d", found ? *found : -1);
    i2c_master_bus_rm_device(chip);
    chip = nullptr;
    return false;
  }
  if (limit_the_charge()) ESP_LOGI(tag, "a battery is charged with 300 mA at most, up to 4.2 V");
  else ESP_LOGE(tag, "the limits of the charge were not taken: connect no battery");
  const auto battery = battery_now();
  ESP_LOGI(tag, "the power chip answers, %s", battery ? "with a battery" : "with no battery");
  return true;
}

std::optional<battery_state> battery_now() {
  if (chip == nullptr) return std::nullopt;
  const auto first   = read(status_at);
  const auto second  = read(status_at + 1);
  const auto percent = read(percent_at);
  if (!first || !second || !percent) return std::nullopt;
  return battery_in(*first, *second, *percent);
}

bool restart_the_power() {
  if (chip == nullptr) return false;
  const auto before = read(switches_at);
  if (!before) return false;
  const std::uint8_t line[]{switches_at, with_bits(*before, restarts_the_power, restarts_the_power)};
  return i2c_master_transmit(chip, line, sizeof line, bus_wait_ms) == ESP_OK;
}

}  // namespace board
