// The speaker: an ES8311 codec on the board's bus and I2S, and an NS4150B amplifier that a pin switches on.

#include "sound.hpp"

#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <numbers>

namespace board {
namespace {

constexpr const char* tag = "sound";

// The board's wiring (Waveshare's schematic and board support code).
constexpr gpio_num_t master_clock = GPIO_NUM_42;
constexpr gpio_num_t bit_clock    = GPIO_NUM_9;
constexpr gpio_num_t word_select  = GPIO_NUM_45;
constexpr gpio_num_t to_the_codec = GPIO_NUM_8;
constexpr gpio_num_t amplifier_on = GPIO_NUM_46;  // high switches the amplifier on
constexpr float amplifier_volts   = 5.0F;
constexpr float codec_volts       = 3.3F;

// A voice needs no more: 16 kHz holds every pitch of a ring, and one channel feeds one speaker.
constexpr std::uint32_t samples_a_second = 16'000;
constexpr std::uint8_t bits_a_sample     = 16;
constexpr std::uint8_t channels          = 1;
constexpr std::int16_t loudest_sample    = 24'000;  // below full scale, so the amplifier does not clip
constexpr std::size_t samples_a_piece    = 256;     // 16 ms: how soon hush() is heard
constexpr std::uint32_t ms_a_second      = 1'000;

constexpr std::size_t waiting_tunes  = 4;
constexpr std::uint32_t task_stack   = 4'096;
constexpr UBaseType_t task_priority = 5;

struct tune {
  std::array<note, most_notes> notes;
  std::size_t count;
  loudness how_loud;
};

constinit esp_codec_dev_handle_t speaker = nullptr;
constinit QueueHandle_t tunes            = nullptr;
constinit std::atomic<bool> hushed{false};

// One note as samples of a sine, a piece at a time, so that a hush is obeyed between two pieces.
void sound(note n) {
  std::array<std::int16_t, samples_a_piece> piece{};
  const auto all = static_cast<std::size_t>(samples_a_second * n.lasts.count() / ms_a_second);
  const float step = 2.0F * std::numbers::pi_v<float> * static_cast<float>(n.hertz) / samples_a_second;
  for (std::size_t done = 0; done < all && !hushed; done += piece.size()) {
    const std::size_t now = std::min(piece.size(), all - done);
    for (std::size_t i = 0; i < now; ++i)
      piece[i] = static_cast<std::int16_t>(loudest_sample * std::sin(step * static_cast<float>(done + i)));
    esp_codec_dev_write(speaker, piece.data(), static_cast<int>(now * sizeof piece[0]));
  }
}

void player(void*) {
  tune next{};
  for (;;) {
    if (xQueueReceive(tunes, &next, portMAX_DELAY) != pdTRUE) continue;
    hushed = false;
    esp_codec_dev_set_out_vol(speaker, next.how_loud.percent);
    for (std::size_t i = 0; i < next.count && !hushed; ++i) sound(next.notes[i]);
  }
}

i2s_chan_handle_t start_the_samples() {
  i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  channel.auto_clear        = true;  // silence, not the last piece again, when nothing is written
  i2s_chan_handle_t out     = nullptr;
  if (i2s_new_channel(&channel, &out, nullptr) != ESP_OK) return nullptr;
  i2s_std_config_t wires = {
    .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(samples_a_second),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
    .gpio_cfg = {
      .mclk = master_clock, .bclk = bit_clock, .ws = word_select, .dout = to_the_codec, .din = I2S_GPIO_UNUSED,
      .invert_flags = {},
    },
  };
  if (i2s_channel_init_std_mode(out, &wires) != ESP_OK || i2s_channel_enable(out) != ESP_OK) return nullptr;
  return out;
}

esp_codec_dev_handle_t start_the_codec(i2s_chan_handle_t out, i2c_master_bus_handle_t bus) {
  audio_codec_i2s_cfg_t samples = {.port = I2S_NUM_0, .rx_handle = nullptr, .tx_handle = out};
  audio_codec_i2c_cfg_t control = {.port = I2C_NUM_0, .addr = ES8311_CODEC_DEFAULT_ADDR, .bus_handle = bus};
  const audio_codec_data_if_t* data = audio_codec_new_i2s_data(&samples);
  const audio_codec_ctrl_if_t* ctrl = audio_codec_new_i2c_ctrl(&control);
  const audio_codec_gpio_if_t* pins = audio_codec_new_gpio();
  if (data == nullptr || ctrl == nullptr || pins == nullptr) return nullptr;
  es8311_codec_cfg_t chip{};
  chip.ctrl_if                    = ctrl;
  chip.gpio_if                    = pins;
  chip.codec_mode                 = ESP_CODEC_DEV_WORK_MODE_DAC;
  chip.pa_pin                     = amplifier_on;
  chip.use_mclk                   = true;
  chip.hw_gain.pa_voltage         = amplifier_volts;
  chip.hw_gain.codec_dac_voltage  = codec_volts;
  const audio_codec_if_t* codec   = es8311_codec_new(&chip);
  if (codec == nullptr) return nullptr;
  esp_codec_dev_cfg_t device = {.dev_type = ESP_CODEC_DEV_TYPE_OUT, .codec_if = codec, .data_if = data};
  return esp_codec_dev_new(&device);
}

}  // namespace

bool start_sound() {
  i2c_master_bus_handle_t bus = nullptr;
  if (i2c_master_get_bus_handle(I2C_NUM_0, &bus) != ESP_OK) return false;
  const i2s_chan_handle_t out = start_the_samples();
  if (out == nullptr) return false;
  speaker = start_the_codec(out, bus);
  esp_codec_dev_sample_info_t form = {
    .bits_per_sample = bits_a_sample, .channel = channels, .channel_mask = 0,
    .sample_rate = samples_a_second, .mclk_multiple = 0,
  };
  if (speaker == nullptr || esp_codec_dev_open(speaker, &form) != ESP_CODEC_DEV_OK) {
    ESP_LOGE(tag, "no codec");
    speaker = nullptr;
    return false;
  }
  tunes = xQueueCreate(waiting_tunes, sizeof(tune));
  return tunes != nullptr &&
         xTaskCreate(player, "sound", task_stack, nullptr, task_priority, nullptr) == pdPASS;
}

void play(std::span<const note> notes, loudness how_loud) {
  if (speaker == nullptr || tunes == nullptr) return;
  tune asked{.notes = {}, .count = std::min(notes.size(), most_notes), .how_loud = how_loud};
  std::copy_n(notes.begin(), asked.count, asked.notes.begin());
  xQueueSend(tunes, &asked, 0);
}

void hush() {
  if (tunes == nullptr) return;
  xQueueReset(tunes);
  hushed = true;
}

}  // namespace board
