// The LC76G receiver on the board's bus. It is asked how much text waits, then for that text, as Waveshare's
// example does; the text is NMEA 0183, and the GGA sentence holds the fix.

#include "place.hpp"

#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <span>
#include <string_view>
#include <utility>
#include <algorithm>
#include <array>

namespace board {
namespace {

constexpr const char* tag = "place";

constexpr std::uint16_t asked_at        = 0x50;  // the receiver takes commands here
constexpr std::uint16_t answers_at      = 0x54;  // and answers here
constexpr std::uint16_t written_at      = 0x58;  // and takes a sentence for itself here
constexpr std::uint32_t bus_hz          = 100'000;
constexpr int bus_wait_ms               = 200;
constexpr TickType_t settles            = pdMS_TO_TICKS(100);  // between a command and its answer
constexpr TickType_t between_commands   = pdMS_TO_TICKS(10);
constexpr TickType_t looks_again        = pdMS_TO_TICKS(1'000);
constexpr std::uint8_t how_much_waits[] = {0x08, 0x00, 0x51, 0xAA, 0x04, 0x00, 0x00, 0x00};
constexpr std::uint8_t give_the_text[]  = {0x00, 0x20, 0x51, 0xAA};
constexpr std::size_t length_bytes      = 4;
constexpr std::size_t most_text         = 1'024;
constexpr int most_pieces               = 12;  // of most_text, in one look
constexpr std::size_t longest_sentence  = 100;  // NMEA allows 82
constexpr std::uint32_t task_stack      = 4'096;
constexpr UBaseType_t task_priority     = 3;

constinit i2c_master_dev_handle_t asked   = nullptr;
constinit i2c_master_dev_handle_t answers = nullptr;
constinit i2c_master_dev_handle_t written = nullptr;
constinit i2c_master_bus_handle_t bus     = nullptr;

std::size_t waiting() {
  std::array<std::uint8_t, length_bytes> length{};
  if (i2c_master_transmit(asked, how_much_waits, sizeof how_much_waits, bus_wait_ms) != ESP_OK) return 0;
  vTaskDelay(settles);
  if (i2c_master_receive(answers, length.data(), length.size(), bus_wait_ms) != ESP_OK) return 0;
  std::size_t all = 0;
  for (std::size_t i = length.size(); i-- > 0;) all = all << 8 | length[i];
  return std::min(all, most_text);
}

// The receiver stops sending once nobody read it in time, and a question for its text does not start it
// again: a sentence written to it does. It is asked for its version, which changes nothing in it.
constexpr char wake_sentence[]           = "$PQTMVERNO*58\r\n";
constexpr std::size_t wake_length        = sizeof wake_sentence - 1;
constexpr std::uint8_t take_a_sentence[] = {0x00, 0x10, 0x53, 0xAA, wake_length, 0x00, 0x00, 0x00};
constexpr int silent_looks               = 3;  // with no text, before it is woken again

void wake() {
  vTaskDelay(between_commands);
  if (i2c_master_transmit(asked, take_a_sentence, sizeof take_a_sentence, bus_wait_ms) != ESP_OK) return;
  vTaskDelay(between_commands);
  i2c_master_transmit(written, reinterpret_cast<const std::uint8_t*>(wake_sentence), wake_length, bus_wait_ms);
}

// What came in the first looks, said once: "no fix" alone could also mean that no sentence was ever read.
constexpr int counts_looks = 10;
constinit int sentences    = 0;
constinit int reports      = 0;  // the sentences that carry the place (GGA)

void take_a_line(const char* line) {
  using namespace std::string_view_literals;
  const std::string_view text{line};
  sentences += text.starts_with('$');
  reports   += text.starts_with('$') && text.substr(0, 6).ends_with("GGA"sv);
  read_sentence(line);
}

// Reads `bytes` of the receiver's text and hands each whole line to read_sentence.
void split_into_lines(std::span<const std::uint8_t> text) {
  static std::array<char, longest_sentence> line;
  static std::size_t line_length = 0;
  for (const std::uint8_t byte : text) {
    const char next = static_cast<char>(byte);
    if (next == '\n' || next == '\r') {
      line[line_length] = 0;
      if (line_length != 0) take_a_line(line.data());
      line_length = 0;
    } else if (line_length + 1 < line.size()) {
      line[line_length++] = next;
    }
  }
}

void read_text(std::size_t bytes) {
  static std::array<std::uint8_t, most_text> text;
  std::array<std::uint8_t, sizeof give_the_text + length_bytes> command{};
  std::copy(std::begin(give_the_text), std::end(give_the_text), command.begin());
  for (std::size_t i = 0; i < length_bytes; ++i)
    command[sizeof give_the_text + i] = static_cast<std::uint8_t>(bytes >> (8 * i));
  // The receiver takes no command right after it gave the length: asked at once, it gave no text at all.
  vTaskDelay(between_commands);
  if (i2c_master_transmit(asked, command.data(), command.size(), bus_wait_ms) != ESP_OK) return;
  vTaskDelay(settles);
  if (i2c_master_receive(answers, text.data(), bytes, bus_wait_ms) != ESP_OK) return;
  split_into_lines(std::span{text}.first(bytes));
}

// The receiver keeps some nine kilobytes of text: a look reads until less than a full piece waits, so that
// the place is the newest one and not the one of nine looks ago. Says how many bytes waited last.
std::size_t read_what_waits() {
  std::size_t bytes = 0;
  for (int pieces = 0; pieces < most_pieces && (bytes = waiting()) != 0; ++pieces) {
    read_text(bytes);
    if (bytes < most_text) break;
  }
  return bytes;
}

// The console says how many satellites, never where: the place is the wearer's.
void say_a_change(int& told) {
  const int now = where() ? satellites() : 0;
  if (now == told) return;
  ESP_LOGI(tag, "%s, %d satellites", now != 0 ? "a fix" : "no fix", satellites());
  told = now;
}

// The receiver misses a question while it is busy, and was silent for the first half second of one start in
// several: it is asked until it answers, and a board without one is asked for good, once a second.
void wait_for_the_receiver() {
  bool said = false;
  while (i2c_master_probe(bus, asked_at, bus_wait_ms) != ESP_OK) {
    if (!std::exchange(said, true)) ESP_LOGW(tag, "no receiver answers yet");
    vTaskDelay(looks_again);
  }
}

void receiver(void*) {
  wait_for_the_receiver();
  wake();
  int told   = -1;
  int looks  = 0;
  int silent = 0;
  for (;;) {
    const std::size_t bytes = read_what_waits();
    silent                  = bytes == 0 ? silent + 1 : 0;
    if (silent != 0 && silent % silent_looks == 0) wake();
    if (++looks == counts_looks)
      ESP_LOGI(tag, "in %d looks: %d sentences, %d of them with a place report; %u bytes waited last", looks,
               sentences, reports, static_cast<unsigned>(bytes));
    say_a_change(told);
    vTaskDelay(looks_again);
  }
}

i2c_master_dev_handle_t device(i2c_master_bus_handle_t on, std::uint16_t address) {
  i2c_device_config_t config{};
  config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  config.device_address  = address;
  config.scl_speed_hz    = bus_hz;
  i2c_master_dev_handle_t made = nullptr;
  return i2c_master_bus_add_device(on, &config, &made) == ESP_OK ? made : nullptr;
}

}  // namespace

bool start_place() {
  if (i2c_master_get_bus_handle(I2C_NUM_0, &bus) != ESP_OK) return false;
  asked   = device(bus, asked_at);
  answers = device(bus, answers_at);
  written = device(bus, written_at);
  return asked != nullptr && answers != nullptr && written != nullptr &&
         xTaskCreate(receiver, "place", task_stack, nullptr, task_priority, nullptr) == pdPASS;
}

}  // namespace board
