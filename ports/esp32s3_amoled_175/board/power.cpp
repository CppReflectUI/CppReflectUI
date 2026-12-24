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

constinit i2c_master_dev_handle_t chip = nullptr;

std::optional<std::uint8_t> read(std::uint8_t at) {
  std::uint8_t value = 0;
  if (i2c_master_transmit_receive(chip, &at, 1, &value, 1, bus_wait_ms) != ESP_OK) return std::nullopt;
  return value;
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

}  // namespace board
