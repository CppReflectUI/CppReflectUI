// The speaker: an ES8311 codec on the board's bus and I2S, and an NS4150B amplifier that a pin switches on.

#include "sound.hpp"

#include "fixed_rtos.hpp"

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
constexpr std::uint32_t note_rate        = 16'000;
constexpr std::uint8_t bits_a_sample     = 16;
constexpr std::uint8_t channels          = 1;
constexpr std::size_t samples_a_piece    = 256;     // 16 ms: how soon hush() is heard
constexpr std::uint32_t ms_a_second      = 1'000;

constexpr std::size_t waiting_tunes  = 4;
// The task also opens the codec again for a song of another rate, which logs on this stack.
constexpr std::uint32_t task_stack   = 5'120;
constexpr UBaseType_t task_priority = 5;

constexpr std::size_t samples_a_song_piece = 512;  // 12 ms at 44.1 kHz
// The ring is played again within this of its end, so a song does not come back between two rings.
constexpr TickType_t quiet_after_notes = pdMS_TO_TICKS(500);
constexpr TickType_t looks_while_playing = pdMS_TO_TICKS(10);
constexpr TickType_t looks_at_rest       = pdMS_TO_TICKS(100);

struct tune {
  std::array<note, most_notes> notes;
  std::size_t count;
  loudness how_loud;
};

constinit esp_codec_dev_handle_t speaker = nullptr;
constinit QueueHandle_t tunes            = nullptr;
constinit StaticQueue_t tunes_block{};
std::uint8_t tunes_room[waiting_tunes * sizeof(tune)];
StackType_t player_stack[task_stack];
constinit StaticTask_t player_block{};
constinit std::atomic<bool> hushed{false};
constinit std::atomic<song_stream*> song{nullptr};
constinit std::atomic<std::uint8_t> song_percent{0};
constinit std::atomic<bool> song_muted{false};

// What the codec is set to now: the player task's alone.
struct codec_setting {
  std::uint32_t rate = 0;  // 0: not open
  int percent        = -1;
  int muted          = -1;
};
constinit codec_setting set_to{};

bool open_at(std::uint32_t rate) {
  if (set_to.rate == rate) return true;
  if (set_to.rate != 0) esp_codec_dev_close(speaker);
  esp_codec_dev_sample_info_t form = {
    .bits_per_sample = bits_a_sample, .channel = channels, .channel_mask = 0,
    .sample_rate = rate, .mclk_multiple = 0,
  };
  set_to = {};
  if (esp_codec_dev_open(speaker, &form) != ESP_CODEC_DEV_OK) return false;
  set_to.rate = rate;
  return true;
}

void set_volume(int percent, bool muted) {
  if (set_to.percent != percent) esp_codec_dev_set_out_vol(speaker, percent);
  if (set_to.muted != static_cast<int>(muted)) esp_codec_dev_set_out_mute(speaker, muted);
  set_to.percent = percent;
  set_to.muted   = muted;
}

// One note as samples of a sine, a piece at a time, so that a hush is obeyed between two pieces.
void sound(note n) {
  std::array<std::int16_t, samples_a_piece> piece{};
  const std::uint32_t rate = set_to.rate;
  const auto all = static_cast<std::size_t>(rate * n.lasts.count() / ms_a_second);
  const float step = 2.0F * std::numbers::pi_v<float> * static_cast<float>(n.hertz) / static_cast<float>(rate);
  for (std::size_t done = 0; done < all && !hushed; done += piece.size()) {
    const std::size_t now = std::min(piece.size(), all - done);
    for (std::size_t i = 0; i < now; ++i)
      piece[i] = static_cast<std::int16_t>(loudest_sample * std::sin(step * static_cast<float>(done + i)));
    esp_codec_dev_write(speaker, piece.data(), static_cast<int>(now * sizeof piece[0]));
  }
}

// The notes of one tune, at whatever rate the codec is open: a song's rate stays.
void sound_the_tune(const tune& next) {
  hushed = false;
  if (set_to.rate == 0 && !open_at(note_rate)) return;
  set_volume(next.how_loud.percent, false);
  for (std::size_t i = 0; i < next.count && !hushed; ++i) sound(next.notes[i]);
}

// Hands the codec the next piece of the song. False when there is nothing to play now.
bool play_a_piece(song_stream& from, bool& was_playing) {
  from.ring.obey_skips();
  if (!from.playing) return was_playing = false;
  const std::span<std::int16_t> piece = from.ring.readable(samples_a_song_piece);
  if (piece.empty()) {
    if (was_playing && !from.ending) ++from.underruns;  // the speaker has silence until more comes
    return was_playing = false;
  }
  if (open_at(from.rate)) {
    set_volume(song_percent, song_muted);
    esp_codec_dev_write(speaker, piece.data(), static_cast<int>(piece.size_bytes()));
    was_playing = true;
  }
  from.ring.consume(piece.size());
  return true;
}

TickType_t wait_for_notes() {
  const song_stream* from = song;
  return from != nullptr && from->playing ? looks_while_playing : looks_at_rest;
}

void player(void*) {
  tune next{};
  TickType_t quiet_from = xTaskGetTickCount() - quiet_after_notes;
  bool played           = false;  // the last look handed the codec a piece of the song
  bool was_playing      = false;
  for (;;) {
    if (xQueueReceive(tunes, &next, played ? 0 : wait_for_notes()) == pdTRUE) {
      sound_the_tune(next);
      quiet_from = xTaskGetTickCount();
      played = was_playing = false;
      continue;
    }
    song_stream* from = song;
    played = from != nullptr && xTaskGetTickCount() - quiet_from >= quiet_after_notes &&
             play_a_piece(*from, was_playing);
  }
}

i2s_chan_handle_t start_the_samples() {
  i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  channel.auto_clear        = true;  // silence, not the last piece again, when nothing is written
  i2s_chan_handle_t out     = nullptr;
  if (i2s_new_channel(&channel, &out, nullptr) != ESP_OK) return nullptr;
  i2s_std_config_t wires = {
    .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(note_rate),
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
  if (speaker == nullptr || !open_at(note_rate)) {
    ESP_LOGE(tag, "no codec");
    speaker = nullptr;
    return false;
  }
  tunes = xQueueCreateStatic(waiting_tunes, sizeof(tune), tunes_room, &tunes_block);
  start_task(player, speaker_task_name, player_stack, player_block, task_priority);
  return true;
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

void play_song(song_stream& from) { song = &from; }

void set_song_loudness(loudness how_loud, bool muted) {
  song_percent = how_loud.percent;
  song_muted   = muted;
}

}  // namespace board
