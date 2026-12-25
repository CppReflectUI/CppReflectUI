// The card slot: ESP-IDF's SD host on one data line, and its FAT file system.

#include "card.hpp"

#include "card_sector.hpp"
#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdmmc_cmd.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <string_view>

namespace board {
namespace {

constexpr const char* tag = "card";

constexpr gpio_num_t card_clock   = GPIO_NUM_2;
constexpr gpio_num_t card_command = GPIO_NUM_1;
constexpr gpio_num_t card_data    = GPIO_NUM_3;
// The card's fourth data line, which one data line leaves unused. A card that finds it low as it wakes
// speaks SPI and never answers this host, so the line is pulled up.
constexpr gpio_num_t card_fourth_line = GPIO_NUM_41;

constexpr std::uint8_t data_lines = 1;
constexpr int open_files          = 4;
// FatFs's name for the one volume the board mounts.
constexpr const char* first_volume = "0:";

constexpr sdmmc_slot_config_t slot{
  .clk = card_clock, .cmd = card_command, .d0 = card_data,
  .d1 = GPIO_NUM_NC, .d2 = GPIO_NUM_NC, .d3 = GPIO_NUM_NC,
  .d4 = GPIO_NUM_NC, .d5 = GPIO_NUM_NC, .d6 = GPIO_NUM_NC, .d7 = GPIO_NUM_NC,
  .cd = SDMMC_SLOT_NO_CD, .wp = SDMMC_SLOT_NO_WP,
  .width = data_lines, .flags = SDMMC_SLOT_FLAG_INTERNAL_PULLUP,
};

constexpr esp_vfs_fat_mount_config_t how_it_mounts{
  .format_if_mount_failed = false, .max_files = open_files, .allocation_unit_size = 0,
  .disk_status_check_enable = false, .use_one_fat = false,
};
static_assert(!how_it_mounts.format_if_mount_failed, "the board never formats a card");

constexpr std::uint64_t mebibyte      = 1024 * 1024;
constexpr std::int64_t microseconds_a_ms = 1000;

// The file of try_card().
constexpr const char* check_file  = "/card/CHECK.BIN";
static_assert(std::string_view{check_file}.starts_with(card_path));
constexpr std::size_t check_bytes = 64 * 1024;
constexpr std::size_t kibibyte    = 1024;
constexpr int byte_bits           = 8;

// The slot has no power switch, so a card that a restart cut off in a read may still be busy with it and
// miss the first question.
constexpr int tries               = 4;
constexpr std::uint32_t rests_ms  = 100;

constinit sdmmc_card_t* mounted = nullptr;

// What the card is read and written through when the bytes go to memory the bus cannot reach, such as the
// extra RAM: one sector, which is what the driver moves at a time then. The driver would take such a piece for
// each read, and a connection over Wi-Fi leaves none.
constinit void* through = nullptr;

void* held_piece() {
  if (through == nullptr) through = heap_caps_malloc(sector_bytes, MALLOC_CAP_DMA);
  return through;
}

struct freed {
  void operator()(void* room) const { heap_caps_free(room); }
};
using bytes_of_heap = std::unique_ptr<std::uint8_t[], freed>;
bytes_of_heap take(std::size_t count, std::uint32_t kind) {
  return bytes_of_heap{static_cast<std::uint8_t*>(heap_caps_malloc(count, kind))};
}

std::int64_t ms_since(std::int64_t began) { return (esp_timer_get_time() - began) / microseconds_a_ms; }

const char* said(card_holds holds) {
  switch (holds) {
    case card_holds::nothing: return "no partition table and no file system";
    case card_holds::exfat: return "exFAT";
    case card_holds::exfat_or_ntfs: return "a partition of exFAT or NTFS";
    case card_holds::guid_table: return "a GUID partition table";
    case card_holds::fat: return "a FAT partition that does not mount";
    case card_holds::another: break;
  }
  return "a file system the board does not know";
}

const char* named(BYTE file_system) {
  switch (file_system) {
    case FS_FAT12: return "FAT12";
    case FS_FAT16: return "FAT16";
    case FS_FAT32: return "FAT32";
    default: return "FAT";
  }
}

std::uint64_t bytes_on(const sdmmc_card_t& card) {
  return static_cast<std::uint64_t>(card.csd.capacity) * static_cast<std::uint64_t>(card.csd.sector_size);
}

// The card answered but its file system did not mount: the host is asked once more, without a file system,
// for the card's size and its first sector.
void say_what_the_card_holds() {
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  if (host.init() != ESP_OK) return;
  sdmmc_card_t card{};
  const bytes_of_heap sector = take(sector_bytes, MALLOC_CAP_DMA);
  if (sector != nullptr && sdmmc_host_init_slot(host.slot, &slot) == ESP_OK &&
      sdmmc_card_init(&host, &card) == ESP_OK && sdmmc_read_sectors(&card, sector.get(), 0, 1) == ESP_OK)
    ESP_LOGW(tag, "a card of %llu MiB with %s. The board reads FAT32 in a master boot record: "
                  "in Disk Utility choose Erase, MS-DOS (FAT), Master Boot Record. The watch formats no card",
             bytes_on(card) / mebibyte,
             said(what_holds(std::span<const std::uint8_t, sector_bytes>{sector.get(), sector_bytes})));
  else ESP_LOGW(tag, "a card answered, and its first sector could not be read");
  sdmmc_host_deinit();
}

void say_why_not(esp_err_t why) {
  if (why == ESP_FAIL) say_what_the_card_holds();
  else ESP_LOGW(tag, "no card answers in the slot (%s)", esp_err_to_name(why));
}

std::optional<card_room> room_now() {
  std::uint64_t all = 0, free = 0;
  if (esp_vfs_fat_info(card_path, &all, &free) != ESP_OK) return std::nullopt;
  return card_room{.all = all, .free = free};
}

BYTE file_system_now() {
  FATFS* volume = nullptr;
  DWORD free_clusters = 0;
  return f_getfree(first_volume, &free_clusters, &volume) == FR_OK && volume != nullptr ? volume->fs_type : BYTE{0};
}

constexpr std::uint8_t pattern_at(std::size_t i) { return static_cast<std::uint8_t>(i ^ (i >> byte_bits)); }

bool wrote(std::span<const std::uint8_t> bytes) {
  std::FILE* file = std::fopen(check_file, "wb");
  if (file == nullptr) return false;
  const bool all = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
  return (std::fclose(file) == 0) && all;
}

bool read_back(std::span<std::uint8_t> bytes) {
  std::FILE* file = std::fopen(check_file, "rb");
  if (file == nullptr) return false;
  const bool all = std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size();
  std::fclose(file);
  return all;
}

void fill_with_the_pattern(std::span<std::uint8_t> bytes) {
  for (std::size_t i = 0; i < bytes.size(); ++i) bytes[i] = pattern_at(i);
}

bool is_the_pattern(std::span<const std::uint8_t> bytes) {
  for (std::size_t i = 0; i < bytes.size(); ++i)
    if (bytes[i] != pattern_at(i)) return false;
  return true;
}

// What try_card() found, and how long the card took.
struct checked {
  bool written;
  bool the_same;
  bool gone;
  std::int64_t write_ms;
  std::int64_t read_ms;
};

void say(const checked& found) {
  ESP_LOGI(tag, "check: %u KiB %s in %lld ms, %s in %lld ms, %s", static_cast<unsigned>(check_bytes / kibibyte),
           found.written ? "written" : "not written", found.write_ms,
           found.the_same ? "read back the same" : "not read back the same", found.read_ms,
           found.gone ? "deleted" : "not deleted");
}

// Asks the card until it answers, and says so when it was not at once.
esp_err_t mount() {
  sdmmc_host_t host         = SDMMC_HOST_DEFAULT();
  host.dma_aligned_buffer   = held_piece();
  esp_err_t result          = ESP_ERR_TIMEOUT;
  for (int asked = 1; asked <= tries && result == ESP_ERR_TIMEOUT; ++asked) {
    if (asked > 1) vTaskDelay(pdMS_TO_TICKS(rests_ms));
    result = esp_vfs_fat_sdmmc_mount(card_path, &host, &slot, &how_it_mounts, &mounted);
    if (asked > 1 && result == ESP_OK) ESP_LOGW(tag, "the card answered at try %d", asked);
  }
  return result;
}

}  // namespace

std::optional<card_room> start_card() {
  if (mounted != nullptr) return room_now();
  gpio_set_direction(card_fourth_line, GPIO_MODE_INPUT);
  gpio_set_pull_mode(card_fourth_line, GPIO_PULLUP_ONLY);
  const std::int64_t began = esp_timer_get_time();
  const esp_err_t result   = mount();
  if (result != ESP_OK) {
    mounted = nullptr;
    say_why_not(result);
    return std::nullopt;
  }
  const std::int64_t mounted_in = ms_since(began);
  const auto room = room_now();
  if (!room) return std::nullopt;
  ESP_LOGI(tag, "a card of %llu MiB, %s of %llu MiB with %llu MiB free, %d kHz, mounted in %lld ms, counted in %lld ms",
           bytes_on(*mounted) / mebibyte, named(file_system_now()), room->all / mebibyte, room->free / mebibyte,
           mounted->real_freq_khz, mounted_in, ms_since(began) - mounted_in);
  return room;
}

bool try_card() {
  if (mounted == nullptr) return false;
  const bytes_of_heap bytes = take(check_bytes, MALLOC_CAP_DEFAULT);
  if (bytes == nullptr) return false;
  const std::span<std::uint8_t> all{bytes.get(), check_bytes};
  fill_with_the_pattern(all);
  std::int64_t began          = esp_timer_get_time();
  const bool written          = wrote(all);
  const std::int64_t write_ms = ms_since(began);
  std::ranges::fill(all, std::uint8_t{0});
  began                      = esp_timer_get_time();
  const bool the_same        = written && read_back(all) && is_the_pattern(all);
  const std::int64_t read_ms = ms_since(began);
  const bool gone            = written && std::remove(check_file) == 0;
  say({.written = written, .the_same = the_same, .gone = gone, .write_ms = write_ms, .read_ms = read_ms});
  return the_same && gone;
}

}  // namespace board
