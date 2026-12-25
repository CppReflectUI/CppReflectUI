// The motion chip QMI8658. Its registers and the setting of its step counter are the ones of SensorLib
// (docs/research/watch-live-data.md, "Steps").

#include "steps.hpp"
#include "wrist.hpp"
#include "wrist_seen.hpp"

#include "clock.hpp"
#include "day_steps.hpp"

#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace board {
namespace {

constexpr const char* tag           = "steps";
constexpr std::uint16_t chip_at[]   = {0x6B, 0x6A};  // which one depends on how a pin is wired
constexpr std::uint32_t bus_hz      = 100'000;
constexpr int bus_wait_ms           = 50;
constexpr std::uint8_t kind         = 0x05;

// The registers.
constexpr std::uint8_t kind_at      = 0x00;
constexpr std::uint8_t bus_mode_at  = 0x02;
constexpr std::uint8_t pull_at      = 0x03;  // the accelerometer's range and rate
constexpr std::uint8_t sensors_at   = 0x08;
constexpr std::uint8_t engines_at   = 0x09;
constexpr std::uint8_t command_at   = 0x0A;
constexpr std::uint8_t settings_at  = 0x0B;  // eight bytes that a command reads
constexpr std::uint8_t done_at      = 0x2D;
constexpr std::uint8_t pulls_at     = 0x35;  // three numbers of two bytes
constexpr std::uint8_t is_reset_at  = 0x4D;
constexpr std::uint8_t count_at     = 0x5A;  // three bytes
constexpr std::uint8_t reset_at     = 0x60;

constexpr std::uint8_t reads_on       = 0x40;  // the address moves on while bytes are read
constexpr std::uint8_t four_g_125_hz  = 0x16;
constexpr std::uint8_t accelerometer  = 0x01;
constexpr std::uint8_t done_is_polled = 0x80;
constexpr std::uint8_t step_counter   = 0x10;
constexpr std::uint8_t is_done        = 0x80;
constexpr std::uint8_t reset          = 0xB0;
constexpr std::uint8_t set_the_steps  = 0x0D;
constexpr std::uint8_t seen           = 0x00;
constexpr float of_one_g              = 8192;  // at the range of four g
constexpr float thousandths           = 1000;

// The setting of SensorLib for walking, at 125 samples a second, in two parts of eight bytes. First: 50 samples
// are looked at together, a step moves by 100 thousandths of g and passes 116. Then: a step comes within 2 s and
// not before 0.3 s, and the count begins after 8 steps in a row, one step at a time.
constexpr std::uint8_t which_moves[] = {50, 0, 100, 0, 116, 0, 0x02, 0x01};
constexpr std::uint8_t which_times[] = {250, 0, 37, 8, 0, 1, 0x02, 0x02};

constexpr int looks_for_an_answer = 100;  // of a tick each

constexpr const char* kept_in = "steps";
constexpr const char* kept_as = "day";
using namespace std::chrono_literals;
constexpr auto keeps_no_more_often = 10min;

constinit i2c_master_dev_handle_t chip = nullptr;
constinit day_steps counter;
constinit std::uint32_t written = 0;  // the count in the flash
constinit std::chrono::microseconds written_at{0};

bool read(std::uint8_t at, std::span<std::uint8_t> into) {
  return i2c_master_transmit_receive(chip, &at, 1, into.data(), into.size(), bus_wait_ms) == ESP_OK;
}

std::uint8_t read_one(std::uint8_t at) {
  std::uint8_t value = 0;
  return read(at, {&value, 1}) ? value : 0;
}

bool write(std::uint8_t at, std::uint8_t value) {
  const std::uint8_t bytes[] = {at, value};
  return i2c_master_transmit(chip, bytes, sizeof bytes, bus_wait_ms) == ESP_OK;
}

// Waits until the bit is_done of a register is as asked.
bool comes(std::uint8_t at, std::uint8_t wanted) {
  for (int look = 0; look < looks_for_an_answer; ++look) {
    if ((read_one(at) & is_done) == wanted) return true;
    vTaskDelay(1);
  }
  return false;
}

bool command(std::uint8_t what) {
  return write(command_at, what) && comes(done_at, is_done) && write(command_at, seen) && comes(done_at, 0);
}

bool set_steps(std::span<const std::uint8_t> eight) {
  for (std::size_t i = 0; i < eight.size(); ++i)
    if (!write(static_cast<std::uint8_t>(settings_at + i), eight[i])) return false;
  return command(set_the_steps);
}

bool reset_the_chip() {
  if (!write(reset_at, reset)) return false;
  vTaskDelay(1);  // it takes no question while it resets
  return comes(is_reset_at, is_done);
}

// The counter then starts from zero. A setting is taken while the sensors are off.
bool set_up() {
  return reset_the_chip() && write(bus_mode_at, reads_on) && write(engines_at, done_is_polled) &&
         write(pull_at, four_g_125_hz) && set_steps(which_moves) && set_steps(which_times) &&
         write(engines_at, done_is_polled | step_counter) && write(sensors_at, accelerometer);
}

// The chip has its own power and counts on while the board restarts.
bool counts_already() {
  return (read_one(engines_at) & step_counter) != 0 && read_one(sensors_at) == accelerometer &&
         read_one(pull_at) == four_g_125_hz;
}

bool find_the_chip() {
  i2c_master_bus_handle_t bus = nullptr;
  if (i2c_master_get_bus_handle(I2C_NUM_0, &bus) != ESP_OK) return false;
  for (const std::uint16_t address : chip_at) {
    if (i2c_master_probe(bus, address, bus_wait_ms) != ESP_OK) continue;
    i2c_device_config_t config{};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address  = address;
    config.scl_speed_hz    = bus_hz;
    if (i2c_master_bus_add_device(bus, &config, &chip) != ESP_OK) return false;
    if (read_one(kind_at) == kind) return true;
    i2c_master_bus_rm_device(chip);
    chip = nullptr;
  }
  return false;
}

std::optional<kept_steps> read_the_kept() {
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READONLY, &store) != ESP_OK) return std::nullopt;
  kept_steps kept{};
  std::size_t room = sizeof kept;
  const bool found = nvs_get_blob(store, kept_as, &kept, &room) == ESP_OK && room == sizeof kept;
  nvs_close(store);
  return found ? std::optional{kept} : std::nullopt;
}

bool write_the_kept(const kept_steps& kept) {
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READWRITE, &store) != ESP_OK) return false;
  const bool done = nvs_set_blob(store, kept_as, &kept, sizeof kept) == ESP_OK && nvs_commit(store) == ESP_OK;
  nvs_close(store);
  return done;
}

void keep_now_and_then() {
  const std::chrono::microseconds now{esp_timer_get_time()};
  const auto kept = counter.to_keep();
  if (!kept || kept->walked == written || now - written_at < keeps_no_more_often) return;
  written_at = now;
  if (write_the_kept(*kept)) written = kept->walked;
}

// How hard the chip is pulled, in hundredths of g: at rest that is the weight, 100.
int weight() {
  std::array<std::uint8_t, 6> bytes{};
  if (!read(pulls_at, bytes)) return 0;
  float sum = 0;
  for (std::size_t i = 0; i < bytes.size(); i += 2) {
    const auto raw = static_cast<std::int16_t>(bytes[i] | bytes[i + 1] << 8);
    const float g  = static_cast<float>(raw) / of_one_g;
    sum += g * g;
  }
  return static_cast<int>(std::sqrt(sum) * 100);
}

constinit wrist_seen of_the_wrist;

}  // namespace

std::optional<wrist> wrist_now() {
  std::array<std::uint8_t, 6> bytes{};
  if (chip == nullptr || !read(pulls_at, bytes)) return std::nullopt;
  const auto along = [&](std::size_t axis) {
    const auto raw = static_cast<std::int16_t>(bytes[2 * axis] | bytes[2 * axis + 1] << 8);
    return static_cast<int>(static_cast<float>(raw) * thousandths / of_one_g);
  };
  return of_the_wrist.read({along(0), along(1), along(2)});
}

bool start_steps() {
  if (!find_the_chip()) {
    ESP_LOGW(tag, "no motion chip answers");
    return false;
  }
  if (const auto kept = read_the_kept()) counter = day_steps{*kept}, written = kept->walked;
  const bool went_on = counts_already();
  if (!went_on) {
    counter.chip_starts_anew();
    if (!set_up()) {
      ESP_LOGW(tag, "the motion chip takes no setting");
      return false;
    }
    vTaskDelay(pdMS_TO_TICKS(50));  // its first sample
  }
  ESP_LOGI(tag, "the motion chip %s, and is pulled with %d hundredths of g",
           went_on ? "counted on" : "starts to count", weight());
  return true;
}

std::optional<int> steps_today() {
  std::array<std::uint8_t, 3> bytes{};
  if (chip == nullptr || !read(count_at, bytes)) return std::nullopt;
  const std::uint32_t says = bytes[0] | std::uint32_t{bytes[1]} << 8 | std::uint32_t{bytes[2]} << 16;
  counter.counted(says, local_time());
  keep_now_and_then();
  return static_cast<int>(counter.today());
}

}  // namespace board
