// The LC76G receiver on the board's bus. It is asked how much text waits, then for that text, as Waveshare's
// example does; the text is NMEA 0183, and the GGA sentence holds the fix.

#include "place.hpp"

#include "asked_again.hpp"
#include "fixed_rtos.hpp"

#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

#include <charconv>
#include <span>
#include <string_view>
#include <utility>
#include <algorithm>
#include <array>
#include <chrono>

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
constexpr std::uint32_t task_stack      = 6'144;  // the write to flash runs in this task
constexpr UBaseType_t task_priority     = 3;

constinit i2c_master_dev_handle_t asked   = nullptr;
constinit i2c_master_dev_handle_t answers = nullptr;
constinit i2c_master_dev_handle_t written = nullptr;
constinit i2c_master_bus_handle_t bus     = nullptr;

// The receiver does not acknowledge a transfer while it is busy or asleep. Its maker's sample waits 10 ms before
// every transfer and asks again up to 20 times (Quectel's I2C application note for the LC76G).
constexpr int asks_at_most = 20;

// Each says which try the receiver took, or 0 when it took none.
int sent(i2c_master_dev_handle_t to, std::span<const std::uint8_t> bytes) {
  return tries_until(asks_at_most, [&] {
    vTaskDelay(between_commands);
    return i2c_master_transmit(to, bytes.data(), bytes.size(), bus_wait_ms) == ESP_OK;
  });
}

int got(i2c_master_dev_handle_t from, std::span<std::uint8_t> bytes) {
  return tries_until(asks_at_most, [&] {
    vTaskDelay(between_commands);
    return i2c_master_receive(from, bytes.data(), bytes.size(), bus_wait_ms) == ESP_OK;
  });
}

std::size_t waiting() {
  std::array<std::uint8_t, length_bytes> length{};
  if (sent(asked, how_much_waits) == 0) return 0;
  vTaskDelay(settles);
  if (got(answers, length) == 0) return 0;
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
  const int announced = sent(asked, take_a_sentence);
  if (announced == 0) return;
  const int taken = sent(written, std::span{reinterpret_cast<const std::uint8_t*>(wake_sentence), wake_length});
  if (announced != 1 || taken != 1)
    ESP_LOGI(tag, "the receiver was woken: it took the announcement at try %d and the sentence at try %d", announced,
             taken);
}

// What the receiver hears, said on the console every few looks while there is no fix: "no fix" alone does not
// tell a receiver with no antenna from one under a roof. Counts and strengths only, never the place.
constexpr int says_every = 10;  // looks
constinit int sentences  = 0;
constinit int reports    = 0;  // the sentences that carry the place (GGA)
constinit int fixes      = 0;  // of them, the ones that say the receiver has a fix
constinit int sky_lines  = 0;  // the sentences that list satellites (GSV)
constinit int in_view    = 0;  // satellites the receiver expects in the sky, summed over the systems
constinit int heard_in_looks = 0;  // of them, the ones with a signal
constinit int strongest  = 0;  // in dB-Hz

// The field `number` of a sentence, counted from 0 for its name; the checksum is cut off the last.
std::string_view field(std::string_view sentence, int number) {
  sentence = sentence.substr(0, sentence.find('*'));
  for (; number > 0 && !sentence.empty(); --number) {
    const std::size_t comma = sentence.find(',');
    sentence                = comma == sentence.npos ? std::string_view{} : sentence.substr(comma + 1);
  }
  return sentence.substr(0, sentence.find(','));
}

int number_of(std::string_view text) {
  int value = 0;
  std::from_chars(text.data(), text.data() + text.size(), value);
  return value;
}

void count_the_satellites(const char* line) {
  const listed told  = listed_in(line);
  in_view           += told.expected;
  heard_in_looks    += told.heard;
  strongest          = std::max(strongest, told.strongest);
}

constexpr int quality_field = 6;  // of a GGA sentence: 0 says no fix

void take_a_line(const char* line) {
  using namespace std::string_view_literals;
  const std::string_view text{line};
  if (text.starts_with('$')) {
    const std::string_view kind = text.substr(0, 6).substr(3);
    ++sentences;
    if (kind == "GGA"sv) {
      ++reports;
      fixes += number_of(field(text, quality_field)) > 0;
    }
    if (kind == "GSV"sv) {
      ++sky_lines;
      count_the_satellites(line);
    }
  }
  read_sentence(line);
}

void say_what_is_heard(int looks) {
  ESP_LOGI(tag, "in %d looks: %d sentences, %d place reports, %d of them with a fix; %d satellite lists: %d "
                "expected, %d heard, the strongest %d dB-Hz", looks, sentences, reports, fixes, sky_lines, in_view, heard_in_looks, strongest);
  sentences = reports = fixes = sky_lines = in_view = heard_in_looks = strongest = 0;
}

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
  if (sent(asked, command) == 0) return;
  vTaskDelay(settles);
  if (got(answers, std::span{text}.first(bytes)) == 0) return;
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

// The last place is kept in flash, as one number, so that the watch has a place to show after a restart with
// no sky in sight. The console never says the numbers.
constexpr const char* kept_in = "place";
constexpr const char* kept_as = "at";

std::optional<place> read_the_kept_place() {
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READONLY, &store) != ESP_OK) return std::nullopt;
  std::int64_t both = 0;
  const bool read   = nvs_get_i64(store, kept_as, &both) == ESP_OK;
  nvs_close(store);
  return read ? std::optional{unpacked(both)} : std::nullopt;
}

bool write_the_kept_place(place at) {
  nvs_handle_t store = 0;
  if (nvs_open(kept_in, NVS_READWRITE, &store) != ESP_OK) return false;
  const bool written = nvs_set_i64(store, kept_as, packed(at)) == ESP_OK && nvs_commit(store) == ESP_OK;
  nvs_close(store);
  return written;
}

std::chrono::seconds since_the_start() {
  return std::chrono::duration_cast<std::chrono::seconds>(
    std::chrono::milliseconds{pdTICKS_TO_MS(xTaskGetTickCount())});
}

void keep_the_place(std::optional<place>& kept, std::chrono::seconds& written_at) {
  const auto here = where();
  if (!here) return;
  restore(*here);  // shown once the fix is lost, written or not
  if (!worth_keeping(kept, *here, since_the_start() - written_at)) return;
  const bool written = write_the_kept_place(*here);
  written_at         = since_the_start();
  if (written) kept = here;
  ESP_LOGI(tag, "the place was %skept, stack never used: %u bytes", written ? "" : "not ",
           static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
}

// The receiver misses a question while it is busy, and was silent for the first half second of one start in
// several: it is asked until it answers, and a board without one is asked for good, once a second.
void wait_for_the_receiver() {
  bool said = false;
  while (i2c_master_probe(bus, asked_at, bus_wait_ms) != ESP_OK) {
    if (!std::exchange(said, true)) ESP_LOGW(tag, "no receiver answers yet");
    // A transfer that a restart of the chip cut off leaves the receiver waiting for its end: a byte read
    // from it ends it.
    std::uint8_t rest = 0;
    i2c_master_receive(answers, &rest, 1, bus_wait_ms);
    vTaskDelay(looks_again);
  }
}

void receiver(void*) {
  wait_for_the_receiver();
  wake();
  int told   = -1;
  int looks  = 0;
  int silent = 0;
  std::optional<place> kept = read_the_kept_place();
  std::chrono::seconds kept_at{-keeps_no_more_often};  // the first move after a restart is written at once
  for (;;) {
    const std::size_t bytes = read_what_waits();
    silent                  = bytes == 0 ? silent + 1 : 0;
    if (silent != 0 && silent % silent_looks == 0) wake();
    if (++looks % says_every == 0 && !where()) say_what_is_heard(says_every);
    say_a_change(told);
    keep_the_place(kept, kept_at);
    vTaskDelay(looks_again);
  }
}

StackType_t receiver_stack[task_stack];
constinit StaticTask_t receiver_block{};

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
  if (const auto kept = read_the_kept_place()) {
    restore(*kept);
    ESP_LOGI(tag, "a kept place was read");
  }
  if (asked == nullptr || answers == nullptr || written == nullptr) return false;
  start_task(receiver, "place", receiver_stack, receiver_block, task_priority);
  return true;
}

}  // namespace board
