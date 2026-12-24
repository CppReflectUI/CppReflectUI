// The music of the card: a task reads an MP3 file in pieces, decodes it, mixes it down to one channel and
// writes it into a ring in the extra RAM, from which the speaker's task plays it (sound.cpp).
//
// The task runs on the chip's other core, where neither LVGL nor the radios run, and below the task that
// sends the frames to the panel: the ring holds more than a second, so decoding can always wait.

#include "music.hpp"

#include "card.hpp"
#include "sound.hpp"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "micro_mp3/mp3_decoder.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <utility>

namespace board {
namespace {

constexpr const char* tag = "music";

constexpr const char* music_folder = "/card/music";
constexpr std::size_t name_bytes   = 256;  // a long name of FAT in UTF-8, as far as it is ever read
constexpr std::size_t most_songs   = 256;  // 64 KiB of names

// The ring between the decoder and the speaker: 128 KiB, 1.3 s at 48 kHz, so that a slow card or a tile of
// the map is not heard.
constexpr std::size_t ring_samples = 64 * 1024;
constexpr std::size_t piece_bytes  = 4 * 1024;  // of one read of the card, short so that the map waits little

constexpr std::uint32_t task_stack   = 8 * 1024;  // in the extra RAM
constexpr UBaseType_t task_priority  = tskIDLE_PRIORITY + 1;
constexpr BaseType_t task_core       = 1;
constexpr TickType_t rests           = pdMS_TO_TICKS(20);
constexpr TickType_t after_a_failure = pdMS_TO_TICKS(100);  // so that a card of broken files is no busy loop
constexpr int most_bad_frames        = 64;  // in a row: then the file is given up
constexpr std::int64_t report_every_us = 10'000'000;
constexpr std::int64_t us_a_second     = 1'000'000;

using song_name = std::array<char, name_bytes>;

// What now_playing() tells of the song that is open. Under `guard`.
struct told {
  song_text title{};
  song_text artist{};
  std::chrono::milliseconds length{};
  std::uint32_t from = 0;  // the ring's count at the first sample that was decoded
  std::chrono::seconds before{};  // where in the song that sample is
  std::int32_t song = 0;
};

constinit std::span<song_name> songs{};
constinit song_stream stream{};
constinit std::atomic<int> steps_asked{0};
constinit SemaphoreHandle_t guard = nullptr;
constinit told current{};

void* extra(std::size_t bytes) { return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }

class card_file final : public file_bytes {
 public:
  explicit card_file(std::FILE* file) : file_(file) {}

  std::size_t read(std::uint64_t at, std::span<std::uint8_t> to) override {
    if (std::fseek(file_, static_cast<long>(at), SEEK_SET) != 0) return 0;
    return std::fread(to.data(), 1, to.size(), file_);
  }

 private:
  std::FILE* file_;
};

// The task's state: the song it decodes and how far it has come.
struct deck {
  micro_mp3::Mp3Decoder decoder;
  std::uint8_t* input = nullptr;  // piece_bytes of the file
  std::int16_t* pcm   = nullptr;  // one frame as the decoder writes it, then as one channel
  std::FILE* file     = nullptr;
  std::size_t at      = 0;  // the song of the list
  std::chrono::seconds begins{};  // where the song that is opened next goes on
  std::span<const std::uint8_t> waiting{};  // read and not yet decoded
  std::uint64_t left   = 0;                 // of the file's sound, not yet read
  std::uint64_t played = 0;                 // samples of this song handed to the ring
  int bad_frames       = 0;
  std::size_t failures = 0;  // songs in a row that gave no sound
  bool draining        = false;  // decoded to its end, and still in the ring
  // Since the last line of the console.
  std::int64_t decoding_us = 0;
  std::int64_t sound_us    = 0;
  std::int64_t said_at     = 0;
};

void close(deck& d) {
  if (d.file != nullptr) std::fclose(d.file);
  d.file     = nullptr;
  d.draining = false;
  d.waiting  = {};
}

void publish(const mp3_facts& facts, const song_name& name, std::chrono::seconds before) {
  xSemaphoreTake(guard, portMAX_DELAY);
  current = {.title  = facts.title[0] != 0 ? facts.title : title_from_name(name.data()),
             .artist = facts.artist,
             .length = facts.length,
             .from   = stream.ring.written(),
             .before = before,
             .song   = song_id(name.data())};
  xSemaphoreGive(guard);
}

// Opens the song d.at and tells of it. False when it cannot be read or holds no sound.
bool open_song(deck& d) {
  char path[sizeof "/card/music/" + name_bytes];
  const song_name& name = songs[d.at];
  std::snprintf(path, sizeof path, "%s/%s", music_folder, name.data());
  d.file = std::fopen(path, "rb");
  if (d.file == nullptr || std::fseek(d.file, 0, SEEK_END) != 0) return false;
  const long size = std::ftell(d.file);
  card_file bytes{d.file};
  const auto facts = read_mp3(bytes, size < 0 ? 0 : static_cast<std::uint64_t>(size));
  const std::chrono::seconds asked = std::exchange(d.begins, {});  // of this song alone, also when it fails
  if (!facts) return false;
  const std::chrono::seconds begins = asked < facts->length ? asked : std::chrono::seconds{};
  const std::uint64_t first         = byte_at(facts->sound_from, facts->sound_to, begins, facts->length);
  if (std::fseek(d.file, static_cast<long>(first), SEEK_SET) != 0) return false;
  d.decoder.reset();
  d.left       = facts->sound_to - first;
  d.played     = 0;
  d.bad_frames = 0;
  publish(*facts, name, begins);
  ESP_LOGI(tag, "a song of %lld s", static_cast<long long>(facts->length.count() / 1000));
  return true;
}

// The song gave no sound: on to the next, and when none of them gives any, the music stops.
void give_up(deck& d) {
  close(d);
  d.at = stepped(d.at, 1, songs.size());
  ++d.failures;
  ESP_LOGW(tag, "a file was not played (%u in a row)", static_cast<unsigned>(d.failures));
  if (d.failures >= songs.size()) stream.playing = false;
  vTaskDelay(after_a_failure);
}

// The song's last sample was decoded: the next one begins when this one has been heard.
void finish(deck& d) {
  d.draining    = true;
  stream.ending = true;
  if (!stream.ring.empty()) {
    vTaskDelay(rests);
    return;
  }
  if (d.played == 0) return give_up(d);
  d.failures = 0;
  close(d);
  d.at = stepped(d.at, 1, songs.size());
}

// The speaker takes the new rate once what was decoded at the old one has been heard.
void take_the_rate(const deck& d) {
  const std::uint32_t rate = d.decoder.get_sample_rate();
  if (rate == stream.rate) return;
  stream.ending = true;
  while (!stream.ring.empty() && steps_asked == 0) vTaskDelay(rests);
  stream.rate = rate;
  ESP_LOGI(tag, "%u Hz, %u channels, %u kbit/s", static_cast<unsigned>(rate),
           static_cast<unsigned>(d.decoder.get_channels()), static_cast<unsigned>(d.decoder.get_bitrate()));
}

void refill(deck& d) {
  if (!d.waiting.empty() || d.left == 0) return;
  const std::size_t got = std::fread(d.input, 1, std::min<std::uint64_t>(d.left, piece_bytes), d.file);
  d.left    = got == 0 ? 0 : d.left - got;
  d.waiting = {d.input, got};
}

void hand_over(deck& d, std::size_t frames) {
  const unsigned channels  = d.decoder.get_channels();
  const std::size_t count  = mix_down({d.pcm, frames * channels}, channels, {d.pcm, frames});
  stream.ring.write({d.pcm, count});
  stream.ending = false;
  d.played += count;
  d.sound_us += static_cast<std::int64_t>(count) * us_a_second / std::max<std::uint32_t>(stream.rate, 1);
}

// One call of the decoder, and what it gives.
void decode_some(deck& d) {
  refill(d);
  std::size_t consumed = 0, frames = 0;
  const std::int64_t began = esp_timer_get_time();
  const micro_mp3::Mp3Result result =
    d.decoder.decode(d.waiting.data(), d.waiting.size(), reinterpret_cast<std::uint8_t*>(d.pcm),
                     micro_mp3::MP3_MIN_OUTPUT_BUFFER_BYTES, consumed, frames);
  d.decoding_us += esp_timer_get_time() - began;
  d.waiting = d.waiting.subspan(std::min(consumed, d.waiting.size()));
  if (result == micro_mp3::MP3_STREAM_INFO_READY || result == micro_mp3::MP3_STREAM_INFO_CHANGED)
    return take_the_rate(d);
  if (result == micro_mp3::MP3_DECODE_ERROR) {
    if (++d.bad_frames > most_bad_frames) finish(d);
    return;
  }
  if (result < 0) return give_up(d);
  if (frames > 0) {
    d.bad_frames = 0;
    return hand_over(d, frames);
  }
  // Nothing taken and nothing given: the decoder wants more, and the file has no more.
  if (consumed == 0 && d.left == 0) finish(d);
  else if (consumed == 0 && !d.waiting.empty()) give_up(d);
}

void obey_a_skip(deck& d) {
  const int steps = steps_asked.exchange(0);
  if (steps == 0) return;
  close(d);
  stream.ending = true;
  stream.ring.skip();
  d.begins   = {};
  d.at       = stepped(d.at, steps, songs.size());
  d.failures = 0;
}

void say_how_it_goes(deck& d, TaskHandle_t speaker_task) {
  if (esp_timer_get_time() - d.said_at < report_every_us) return;
  d.said_at = esp_timer_get_time();
  if (stream.playing && d.sound_us > 0)
    ESP_LOGI(tag, "decoding %lld ms per s of sound, %u underruns, %u bytes of own RAM free, "
                  "stack left %u (music) %u (sound)",
             static_cast<long long>(d.decoding_us * 1000 / d.sound_us), static_cast<unsigned>(stream.underruns),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
             static_cast<unsigned>(speaker_task == nullptr ? 0 : uxTaskGetStackHighWaterMark(speaker_task)));
  d.decoding_us = 0;
  d.sound_us    = 0;
}

// One turn of the task: the next thing the music needs.
void turn(deck& d) {
  obey_a_skip(d);
  // Every song failed: nothing is tried again until the wearer asks.
  if (d.failures >= songs.size()) {
    if (!stream.playing) return vTaskDelay(rests);
    d.failures = 0;
  }
  if (d.file == nullptr) {
    if (!open_song(d)) give_up(d);
    return;
  }
  if (d.draining) return finish(d);
  if (stream.ring.free() < micro_mp3::MP3_MAX_SAMPLES_PER_FRAME) return vTaskDelay(rests);
  decode_some(d);
}

struct rooms {
  std::uint8_t* input;
  std::int16_t* pcm;
};
constinit rooms taken{};
constinit std::size_t first_song = 0;
constinit std::chrono::seconds first_begins{};

void music_task(void*) {
  deck d{};
  d.input = taken.input;
  d.pcm   = taken.pcm;
  d.at     = first_song;
  d.begins = first_begins;
  const TaskHandle_t speaker_task = xTaskGetHandle(speaker_task_name);
  for (;;) {
    turn(d);
    say_how_it_goes(d, speaker_task);
  }
}

// The songs of the folder, by name. Says how many, and how many it left out, never which.
std::span<song_name> read_the_folder(std::span<song_name> room) {
  DIR* folder = ::opendir(music_folder);
  if (folder == nullptr) return {};
  std::size_t count = 0, left_out = 0;
  while (const ::dirent* found = ::readdir(folder)) {
    const std::string_view name{found->d_name};
    if (!is_song_name(name)) continue;
    if (count == room.size() || name.size() >= name_bytes) {
      ++left_out;
      continue;
    }
    room[count] = {};
    std::ranges::copy(name, room[count++].begin());
  }
  ::closedir(folder);
  const std::span<song_name> out = room.first(count);
  std::ranges::sort(out, comes_before, [](const song_name& n) { return std::string_view{n.data()}; });
  ESP_LOGI(tag, "%u songs, %u left out", static_cast<unsigned>(count), static_cast<unsigned>(left_out));
  return out;
}

bool make_room() {
  auto* names = static_cast<song_name*>(extra(most_songs * sizeof(song_name)));
  auto* ring  = static_cast<std::int16_t*>(extra(ring_samples * sizeof(std::int16_t)));
  taken       = {.input = static_cast<std::uint8_t*>(extra(piece_bytes)),
                 .pcm   = static_cast<std::int16_t*>(extra(micro_mp3::MP3_MIN_OUTPUT_BUFFER_BYTES))};
  guard       = xSemaphoreCreateMutex();
  if (names == nullptr || ring == nullptr || taken.input == nullptr || taken.pcm == nullptr || guard == nullptr)
    return false;
  songs = {names, most_songs};
  stream.ring.use({ring, ring_samples});
  return true;
}

}  // namespace

bool start_music(song_place from) {
  if (!make_room()) return false;
  songs = read_the_folder(songs);
  if (songs.empty()) return false;
  const auto kept = std::ranges::find(songs, from.song, [](const song_name& n) { return song_id(n.data()); });
  if (kept != songs.end()) {
    first_song   = static_cast<std::size_t>(kept - songs.begin());
    first_begins = from.played;
  }
  // Until the task has read the song, its name stands for it.
  const song_name& name = songs[first_song];
  current = {.title = title_from_name(name.data()), .before = first_begins, .song = song_id(name.data())};
  play_song(stream);
  return xTaskCreatePinnedToCoreWithCaps(music_task, "music", task_stack, nullptr, task_priority, nullptr, task_core,
                                         MALLOC_CAP_SPIRAM) == pdPASS;
}

std::optional<music_now> now_playing() {
  if (songs.empty() || guard == nullptr) return std::nullopt;
  xSemaphoreTake(guard, portMAX_DELAY);
  const told song = current;
  xSemaphoreGive(guard);
  const std::uint32_t rate = stream.rate;
  const std::uint32_t samples = rate == 0 ? 0 : heard(stream.ring.taken(), song.from);
  const auto length = std::chrono::duration_cast<std::chrono::seconds>(song.length);
  const std::chrono::seconds played = song.before + std::chrono::seconds{rate == 0 ? 0 : samples / rate};
  return music_now{.title = song.title, .artist = song.artist, .played = std::min(played, length),
                   .length = length, .playing = stream.playing, .song = song.song};
}

void play_music(bool on) { stream.playing = on; }

void skip_songs(int steps) { steps_asked += steps; }

}  // namespace board
