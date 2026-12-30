// The only file that knows ESP-IDF: the panel (CO5300 on QSPI) and the touch chip (CST9217 on I2C) of the
// Waveshare ESP32-S3-Touch-AMOLED-1.75. The pins, the start-up commands and the column offset are the
// vendor's (waveshareteam/Waveshare-ESP32-components, bsp/esp32_s3_touch_amoled_1_75, Apache License 2.0).

#include "amoled_175.hpp"
#include "calendar_link.hpp"
#include "card.hpp"
#include "net.hpp"
#include "panel_parts.hpp"
#include "power.hpp"
#include "songs_in.hpp"
#include "sound.hpp"
#include "wrist.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_lcd_co5300.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_heap_caps.h"
#include "esp_lcd_touch_cst9217.h"
#include "touch_report.hpp"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "fixed_rtos.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace board {
namespace {

constexpr char tag[] = "amoled_175";

// The schematic's pins.
constexpr gpio_num_t panel_clock  = GPIO_NUM_38;
constexpr gpio_num_t panel_select = GPIO_NUM_12;
constexpr gpio_num_t panel_reset  = GPIO_NUM_39;
constexpr std::array panel_data{GPIO_NUM_4, GPIO_NUM_5, GPIO_NUM_6, GPIO_NUM_7};
constexpr gpio_num_t bus_data        = GPIO_NUM_15;
constexpr gpio_num_t bus_clock       = GPIO_NUM_14;
constexpr gpio_num_t touch_reset     = GPIO_NUM_40;
constexpr gpio_num_t touch_interrupt = GPIO_NUM_11;

constexpr spi_host_device_t panel_bus = SPI2_HOST;
constexpr gpio_num_t button           = GPIO_NUM_0;  // BOOT: it is a button like any other once the chip has started
constexpr int bits_a_pixel            = 16;
constexpr int bytes_a_pixel           = bits_a_pixel / 8;
// The controller's memory is 480 columns wide and the glass begins at the sixth. The watch is worn with USB-C at 6
// o'clock, so the controller turns the picture by a quarter: a line of it goes to a column, counted from the far end.
constexpr int memory_columns = 480;
constexpr int first_column   = 6;
constexpr int first_line     = memory_columns - across - first_column;
// Turned, the controller counts the lines of a piece up to line 465 of its memory and then goes on at the piece's
// first line, although it takes a piece that begins past that line: a piece ends there or begins there.
constexpr int memory_lines     = 466;
constexpr int counter_turns_at = memory_lines - first_line;
constexpr std::size_t cache_line      = 64;  // CONFIG_ESP32S3_DATA_CACHE_LINE_64B
constexpr std::uint32_t look_every_ms = 10;
// The most lines of one piece sent to the panel. A larger piece goes in parts.
// Twenty lines a piece: the two buffers the pieces are sent from are the chip's own RAM, and forty lines
// left Wi-Fi no room beside Bluetooth (its start failed with 33 KB free; it takes 31 KB of 70 KB now).
constexpr int most_lines         = 20;
constexpr std::size_t most_bytes = static_cast<std::size_t>(across) * most_lines * bytes_a_pixel;
constexpr std::uint32_t touch_bus_hz = 400'000;
// The panel's bus, as the driver sets it for four data lines.
constexpr unsigned panel_hz         = 80'000'000;
constexpr std::size_t pieces_queued = 10;
constexpr int command_bits          = 32;
constexpr int parameter_bits        = 8;
constexpr int touch_command_bits    = 8;
// How long a piece may take before the board gives up on it, in ms: a whole frame takes about 30.
constexpr std::uint32_t sent_within_ms = 1000;
constexpr std::uint32_t us_a_ms        = 1000;

// The panel's start-up commands: {command, parameters, how many, ms to wait after it}.
constexpr std::uint8_t page_20[]{0x20}, x19[]{0x10}, x1c[]{0xA0}, page_00[]{0x00}, xc4[]{0x80},
  rgb565[]{0x55}, tearing[]{0x00}, control[]{0x20}, brightest[]{0xFF}, hbm[]{0xFF},
  columns[]{0x00, 0x06, 0x01, 0xD7}, rows[]{0x00, 0x00, 0x01, 0xD1};
constexpr unsigned after_rows_ms = 600, after_wake_ms = 600;
constexpr co5300_lcd_init_cmd_t start_up[]{
  {0xFE, page_20, sizeof page_20, 0},
  {0x19, x19, sizeof x19, 0},
  {0x1C, x1c, sizeof x1c, 0},
  {0xFE, page_00, sizeof page_00, 0},
  {0xC4, xc4, sizeof xc4, 0},
  {0x3A, rgb565, sizeof rgb565, 0},
  {0x35, tearing, sizeof tearing, 0},
  {0x53, control, sizeof control, 0},
  {0x51, brightest, sizeof brightest, 0},
  {0x63, hbm, sizeof hbm, 0},
  {0x2A, columns, sizeof columns, 0},
  {0x2B, rows, sizeof rows, after_rows_ms},
  {0x11, nullptr, 0, after_wake_ms},
  {0x29, nullptr, 0, 0},
};

// One board, so its handles live here and the header names none of them.
constinit esp_lcd_panel_handle_t panel = nullptr;
constinit esp_lcd_touch_handle_t touch = nullptr;
// Set by the touch chip's interrupt: it has a report. The chip does not answer between its reports, and the
// driver then resets it, which takes a tenth of a second.
constinit std::atomic<bool> report_waits{false};
void report_ready(esp_lcd_touch_handle_t) { report_waits.store(true, std::memory_order_relaxed); }
// How long a finger may stay down with no report before the board takes it as lifted, in microseconds.
constexpr std::int64_t lifted_after_us = 300'000;
// Where the chip's report is, how a register is sent, and how long the chip needs before it answers.
constexpr std::uint16_t touch_report_register = 0xD000;
constexpr unsigned report_register_shift      = 8;
constexpr std::uint16_t report_register_mask  = 0xFF;
constexpr int report_pause_ms                 = 2;
constinit std::size_t fingers_heard = 0;  // what the chip's last report held, for the console

// The buffers that pieces are sent from: the bus reads after the call that queued it has returned, so it cannot
// be the display's band.
alignas(4) constinit std::byte sending[most_bytes]{};

// The panel's tearing-effect pulse: it starts a new scan of its memory, about 60 times a second.
constexpr gpio_num_t panel_scan_starts  = GPIO_NUM_13;
constinit SemaphoreHandle_t scan_starts = nullptr;
constinit StaticSemaphore_t scan_starts_block{};
void scan_started(void*) {
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(scan_starts, &woken);
  portYIELD_FROM_ISR(woken);
}
// Two buffers take turns, so that one is filled while the other is sent.
alignas(4) constinit std::byte sending_too[most_bytes]{};
constinit SemaphoreHandle_t free_buffers = nullptr;
constinit StaticSemaphore_t free_buffers_block{};

bool piece_sent(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*) {
  BaseType_t woken = pdFALSE;
  if (free_buffers != nullptr) xSemaphoreGiveFromISR(free_buffers, &woken);
  return woken == pdTRUE;
}

// The buffer to fill next. The pieces are sent in the order they are given, so the buffer whose turn it is is
// free as soon as one of the two is.
constexpr UBaseType_t buffers = 2;
constinit int turn            = 0;
std::byte* free_buffer() {
  xSemaphoreTake(free_buffers, pdMS_TO_TICKS(sent_within_ms));
  std::byte* buffer = turn == 0 ? sending : sending_too;
  turn ^= 1;
  return buffer;
}

// A picture of the screen for a test with nobody at the desk: a copy of every piece the panel was sent, kept
// from the first time the console asks for the screen, so a watch that is never asked pays nothing. It holds
// what a slide of pictures showed too, which no frame of LVGL's does.
constinit std::byte* sent_copy    = nullptr;
constinit lv_display_t* shown_on  = nullptr;
constinit std::int64_t print_at_us = 0;
constexpr std::size_t copy_bytes  = static_cast<std::size_t>(across) * across * bytes_a_pixel;
// The byte the console sends to ask for the screen, and how long the screen then has to be drawn whole.
constexpr char screen_asked        = 's';
constexpr std::int64_t drawn_in_us = 700'000;
// A run of equal pixels is one record of eight hex digits, its length and the pixel; a line holds 16 of them.
constexpr unsigned longest_run    = 0xFFFF;
constexpr unsigned records_a_line = 16;

void keep(crui::area piece, const std::byte* buffer) {
  if (sent_copy == nullptr) return;
  const std::size_t line = static_cast<std::size_t>(piece.width) * bytes_a_pixel;
  for (int row = 0; row < piece.height; ++row)
    std::memcpy(
      sent_copy + (static_cast<std::size_t>(piece.y + row) * across + static_cast<std::size_t>(piece.x)) * bytes_a_pixel,
      buffer + static_cast<std::size_t>(row) * line, line
    );
}

// A whole screen as the panel takes it: its lines, `stride` bytes apart.
struct screen_lines {
  const std::byte* lines = nullptr;
  std::size_t stride     = 0;

  unsigned pixel_at(std::size_t i) const {
    const std::byte* at = lines + i / across * stride + i % across * bytes_a_pixel;
    return std::to_integer<unsigned>(at[0]) << 8 | std::to_integer<unsigned>(at[1]);
  }
};

// Prints a screen between two marker lines, as runs of equal pixels. tools/board_screen.py reads it.
void print_the_screen(screen_lines screen) {
  const auto pixel_at      = [screen](std::size_t i) { return screen.pixel_at(i); };
  const std::size_t pixels = static_cast<std::size_t>(across) * across;
  std::printf("\nSCREEN-BEGIN %d %d\n", across, across);
  unsigned records = 0;
  for (std::size_t i = 0; i < pixels;) {
    const unsigned pixel = pixel_at(i);
    unsigned run         = 1;
    while (i + run < pixels && run < longest_run && pixel_at(i + run) == pixel) ++run;
    std::printf("%04X%04X", run, pixel);
    if (++records % records_a_line == 0) {
      std::printf("\n");
      vTaskDelay(1);  // the console drains, and the watchdog is fed
    }
    i += run;
  }
  std::printf("\nSCREEN-END %u\n", records);
  std::fflush(stdout);
}

// The console's driver: without it the chip reads nothing from the console. Its buffers hold a line of runs.
constexpr std::uint32_t console_bytes = 4096;
void listen_to_the_console() {
  usb_serial_jtag_driver_config_t console{};
  console.tx_buffer_size = console_bytes;
  console.rx_buffer_size = console_bytes;
  if (usb_serial_jtag_driver_install(&console) == ESP_OK) usb_serial_jtag_vfs_use_driver();
}

// What the console may ask for, one line each: `s` for the screen, `c` for a check of the card, and
// `w x0 y0 x1 y1 ms` for a finger that goes down at the first point, moves to the second in a straight line
// in that time, and lifts. The board answers a swipe with the line TOUCH-END when the finger has lifted.
constexpr char card_asked = 'c';
constexpr std::size_t longest_line = link_bytes + 3;  // the calendar's link after its letter and a blank, and one
                                                      // more: a link that was cut here is then too long to be kept
constinit char line_[longest_line]{};
constinit std::size_t line_length = 0;

// A finger the console moves. It is fed where the touch chip's reports are, so the application cannot tell.
struct told_finger {
  crui::point from{};
  crui::point to{};
  std::int64_t began_us = 0;
  std::int64_t lasts_us = 0;
  bool down             = false;
  bool two              = false;  // a second finger goes along its own line in the same time
  crui::point from_second{};
  crui::point to_second{};
};
constinit told_finger told{};
constexpr int swipe_numbers = 5;

// A tone the console asks for: its pitch in hertz, its time in milliseconds and how loud in percent.
constexpr int tone_numbers    = 3;
constexpr int longest_tone_ms = 2'000;
constexpr int full_percent    = 100;

void ask_for_the_screen() {
  if (shown_on == nullptr) return;
  if (sent_copy == nullptr)
    sent_copy = static_cast<std::byte*>(heap_caps_calloc(1, copy_bytes, MALLOC_CAP_SPIRAM));
  if (sent_copy == nullptr) return;
  lv_obj_invalidate(lv_display_get_screen_active(shown_on));
  print_at_us = esp_timer_get_time() + drawn_in_us;
}

// "n <name>\t<password>": the network to join. The line is not written back.
constexpr char network_told = 'n';
bool told_a_network(char* line) {
  if (line[0] != network_told || line[1] != ' ') return false;
  char* const tab = std::strchr(line + 2, '\t');
  if (tab == nullptr) return false;
  *tab = 0;
  join(line + 2, tab + 1);
  return true;
}

// "l <link>": the wearer's calendar, or "l " to forget it. The line is not written back.
constexpr char link_told = 'l';
bool told_a_link(const char* line) {
  if (line[0] != link_told || line[1] != ' ') return false;
  keep_the_calendar_link(line + 2);
  return true;
}

// "p x0 y0 x1 y1 x2 y2 x3 y3 ms": two fingers, the first from (x0, y0) to (x1, y1) and the second from (x2, y2)
// to (x3, y3), both in ms milliseconds. The board answers with TOUCH-END when they have lifted.
constexpr int two_finger_numbers = 9;
bool told_two_fingers(const char* line) {
  if (line[0] != 'p' || line[1] != ' ') return false;
  int n[two_finger_numbers]{};
  const auto on_panel = [](int v) { return std::clamp(v, 0, across - 1); };
  if (std::sscanf(line, "p %d %d %d %d %d %d %d %d %d", &n[0], &n[1], &n[2], &n[3], &n[4], &n[5], &n[6], &n[7], &n[8]) !=
        two_finger_numbers ||
      n[8] <= 0)
    return true;
  told = {
    .from        = {on_panel(n[0]), on_panel(n[1])},
    .to          = {on_panel(n[2]), on_panel(n[3])},
    .began_us    = esp_timer_get_time(),
    .lasts_us    = std::int64_t{n[8]} * us_a_ms,
    .down        = true,
    .two         = true,
    .from_second = {on_panel(n[4]), on_panel(n[5])},
    .to_second   = {on_panel(n[6]), on_panel(n[7])},
  };
  return true;
}

// "a l", "a a", "a s": the wrist is taken as looked at, away or still, until "a -".
constinit std::optional<wrist> wrist_is_told;
bool told_the_wrist(const char* line) {
  if (line[0] != 'a' || line[1] != ' ' || line[3] != 0) return false;
  if (line[2] == 'l') wrist_is_told = wrist::looked_at;
  if (line[2] == 'a') wrist_is_told = wrist::away;
  if (line[2] == 's') wrist_is_told = wrist::still;
  if (line[2] == '-') wrist_is_told.reset();
  return true;
}

// "r": the power goes off and on again, as with a pulled plug. The console says so first, because nothing can
// say it after.
constexpr char power_restart_asked = 'r';
void restart_as_told() {
  ESP_LOGW(tag, "the power is taken off and given back");
  if (!restart_the_power()) ESP_LOGE(tag, "the power chip did not take the restart");
}

// The letter the program asked for, and what it runs.
constinit char program_letter      = 0;
constinit void (*program_told)()   = nullptr;
bool told_the_program(char letter) {
  if (program_told == nullptr || letter != program_letter) return false;
  program_told();
  return true;
}

// The same for a line of the letter and a word.
constinit char word_letter                       = 0;
constinit void (*word_told)(std::string_view)   = nullptr;
bool told_the_program_a_word(const char* line) {
  if (word_told == nullptr || line[0] != word_letter || line[1] != ' ' || line[2] == 0) return false;
  word_told(std::string_view{line + 2});
  return true;
}

// A line of one letter.
bool told_a_letter(const char* line) {
  if (line[0] == 0 || line[1] != 0) return false;
  switch (line[0]) {
    case screen_asked: ask_for_the_screen(); return true;
    case card_asked: static_cast<void>(try_card()); return true;
    case power_restart_asked: restart_as_told(); return true;
    default: return told_the_program(line[0]);
  }
}

// "t hertz ms percent": a tone.
bool told_a_tone(const char* line) {
  int hertz = 0, ms = 0, percent = 0;
  if (std::sscanf(line, "t %d %d %d", &hertz, &ms, &percent) != tone_numbers || hertz <= 0 || ms <= 0) return false;
  const note one{static_cast<std::uint16_t>(hertz), std::chrono::milliseconds{std::min(ms, longest_tone_ms)}};
  play({&one, 1}, {static_cast<std::uint8_t>(std::clamp(percent, 0, full_percent))});
  return true;
}

// "w x0 y0 x1 y1 ms": one finger from (x0, y0) to (x1, y1) in ms milliseconds.
bool told_a_swipe(const char* line) {
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0, ms = 0;
  if (std::sscanf(line, "w %d %d %d %d %d", &x0, &y0, &x1, &y1, &ms) != swipe_numbers || ms <= 0) return false;
  told = {
    .from     = {std::clamp(x0, 0, across - 1), std::clamp(y0, 0, across - 1)},
    .to       = {std::clamp(x1, 0, across - 1), std::clamp(y1, 0, across - 1)},
    .began_us = esp_timer_get_time(),
    .lasts_us = std::int64_t{ms} * us_a_ms,
    .down     = true,
  };
  return true;
}

// Each kind of line knows its own: the first that takes the line ends the search.
void obey(char* line) {
  static_cast<void>(told_the_program_a_word(line) || told_a_network(line) || told_a_link(line) ||
                    take_a_song(line) || told_a_letter(line) ||
                    told_a_tone(line) || told_two_fingers(line) || told_the_wrist(line) || told_a_swipe(line));
}

// Reads what the console sent, a line at a time, and prints the screen once it has been drawn whole.
void answer_the_console() {
  char next = 0;
  while (usb_serial_jtag_read_bytes(&next, 1, 0) == 1) {
    if (next == '\n' || next == '\r') {
      line_[line_length] = 0;
      if (line_length != 0) obey(line_);
      line_length = 0;
    } else if (line_length + 1 < longest_line) {
      line_[line_length++] = next;
    }
  }
  if (print_at_us != 0 && esp_timer_get_time() >= print_at_us) {
    print_at_us = 0;
    print_the_screen({sent_copy, static_cast<std::size_t>(across) * bytes_a_pixel});
  }
}

// Where the told finger is now, and whether it has reached its end.
crui::point told_along(crui::point from, crui::point to, std::int64_t gone) {
  const auto along = [gone](int a, int b) { return a + static_cast<int>((b - a) * gone / told.lasts_us); };
  return {along(from.x, to.x), along(from.y, to.y)};
}
crui::point told_at(std::int64_t now, bool& ended) {
  const std::int64_t gone = std::min(now - told.began_us, told.lasts_us);
  ended                   = gone == told.lasts_us;
  return told_along(told.from, told.to, gone);
}
crui::point told_second_at(std::int64_t now) {
  return told_along(told.from_second, told.to_second, std::min(now - told.began_us, told.lasts_us));
}

// Gives a filled buffer to the panel, which says when it has gone.
void send(crui::area piece, const std::byte* buffer) {
  keep(piece, buffer);
  if (esp_lcd_panel_draw_bitmap(
        panel, piece.x, piece.y, piece.x + piece.width, piece.y + piece.height, buffer
      ) != ESP_OK)
    xSemaphoreGive(free_buffers);
}

// The panel scans 60 times a second: a pulse that has not come in this time is not coming.
constexpr std::uint32_t a_scan_within_ms = 40;

// Waits until the pieces on their way have gone and the panel starts a scan.
void wait_for_a_scan() {
  while (uxSemaphoreGetCount(free_buffers) < buffers) vTaskDelay(1);
  xSemaphoreTake(scan_starts, 0);
  xSemaphoreTake(scan_starts, pdMS_TO_TICKS(a_scan_within_ms));
}

// A whole frame goes to the panel from a task of its own on the chip's other core, as the panel starts a scan,
// so that LVGL draws the next frame meanwhile. The display says which lines changed and keeps the frame as it
// is until the next one is handed over.
constinit crui::drawn_lines sending_now{};
constinit SemaphoreHandle_t frame_waits = nullptr, sender_rests = nullptr;
constexpr std::uint32_t sender_stack = 4096;
constexpr BaseType_t other_core      = 1;
constinit StaticSemaphore_t frame_waits_block{};
constinit StaticSemaphore_t sender_rests_block{};
StackType_t sender_stack_room[sender_stack];
constinit StaticTask_t sender_block{};

void send_frames(void*) {
  for (;;) {
    xSemaphoreTake(frame_waits, portMAX_DELAY);
    wait_for_a_scan();
    const std::size_t line = sending_now.stride;
    const int lines_a_part = std::max<int>(2, static_cast<int>(most_bytes / line) & ~1);
    for (int done = 0, lines = 0; done < sending_now.count; done += lines) {
      lines = lines_of_a_part(
        sending_now.first + done, std::min<int>(lines_a_part, sending_now.count - done), counter_turns_at
      );
      std::byte* buffer = free_buffer();
      std::memcpy(
        buffer,
        sending_now.frame.data() + static_cast<std::size_t>(sending_now.first + done) * line,
        static_cast<std::size_t>(lines) * line
      );
      send({0, sending_now.first + done, across, lines}, buffer);
    }
    xSemaphoreGive(sender_rests);
  }
}

// Waits until the frame before has gone to the panel. The caller then owns the panel's buffers until it gives
// `sender_rests` back or hands a frame over.
void wait_for_the_sender() { xSemaphoreTake(sender_rests, pdMS_TO_TICKS(sent_within_ms)); }

bool start_sender() {
  frame_waits  = xSemaphoreCreateBinaryStatic(&frame_waits_block);
  sender_rests = xSemaphoreCreateBinaryStatic(&sender_rests_block);
  xSemaphoreGive(sender_rests);
  start_task(&send_frames, "frames", sender_stack_room, sender_block, uxTaskPriorityGet(nullptr) + 1, other_core);
  return true;
}

// The columns of line `y` that a picture covers on the panel: [from, to), empty when it covers none.
struct column_range {
  int from = 0;
  int to   = 0;
};
column_range covered(const crui::placed_picture& p, int y) {
  if (y < p.where.y || y >= p.where.y + p.where.height) return {};
  const int from = std::max<int>(0, p.where.x),
            to   = std::min<int>(across, p.where.x + p.where.width);
  return to > from ? column_range{from, to} : column_range{};
}

// Whether the pictures leave a part of line `y` uncovered. Two pictures are told exactly; more are not.
bool leaves_a_gap(std::span<const crui::placed_picture> pictures, int y) {
  if (pictures.size() > 2) return true;
  int from = across, to = 0, sum = 0;
  for (const auto& p : pictures) {
    const column_range c = covered(p, y);
    if (c.to == c.from) continue;
    from = std::min(from, c.from), to = std::max(to, c.to), sum += c.to - c.from;
  }
  return from != 0 || to != across || sum < across;
}

// One line of the panel from the pictures: the later over the earlier, and black where there is none.
void compose_row(std::byte* to, int y, std::span<const crui::placed_picture> pictures) {
  if (leaves_a_gap(pictures, y))
    std::memset(to, 0, static_cast<std::size_t>(across) * bytes_a_pixel);
  for (const auto& p : pictures) {
    const column_range c = covered(p, y);
    if (c.to == c.from) continue;
    std::memcpy(
      to + static_cast<std::size_t>(c.from) * bytes_a_pixel,
      p.pixels.data() + static_cast<std::size_t>(y - p.where.y) * p.stride +
        static_cast<std::size_t>(c.from - p.where.x) * bytes_a_pixel,
      static_cast<std::size_t>(c.to - c.from) * bytes_a_pixel
    );
  }
}

bool ok(esp_err_t result, const char* what) {
  if (result != ESP_OK) ESP_LOGE(tag, "%s: %s", what, esp_err_to_name(result));
  return result == ESP_OK;
}

// The panel's scan pulse, which the frames are sent in time with.
bool start_scan_pulse() {
  scan_starts = xSemaphoreCreateBinaryStatic(&scan_starts_block);
  const gpio_config_t input{
    .pin_bit_mask = 1ULL << panel_scan_starts,
    .mode         = GPIO_MODE_INPUT,
    .pull_up_en   = GPIO_PULLUP_DISABLE,
    .pull_down_en = GPIO_PULLDOWN_DISABLE,
    .intr_type    = GPIO_INTR_POSEDGE
  };
  return ok(gpio_config(&input), "the scan pin") &&
         ok(gpio_install_isr_service(0), "the pin service") &&
         ok(gpio_isr_handler_add(panel_scan_starts, &scan_started, nullptr), "the scan handler");
}

bool start_button() {
  const gpio_config_t input{
    .pin_bit_mask = 1ULL << button,
    .mode         = GPIO_MODE_INPUT,
    .pull_up_en   = GPIO_PULLUP_ENABLE,
    .pull_down_en = GPIO_PULLDOWN_DISABLE,
    .intr_type    = GPIO_INTR_DISABLE
  };
  return ok(gpio_config(&input), "the button");
}

bool turn_the_picture() {
  return ok(esp_lcd_panel_set_gap(panel, 0, first_line), "the panel's first line") &&
         ok(esp_lcd_panel_swap_xy(panel, true), "the picture's turn") &&
         ok(esp_lcd_panel_mirror(panel, true, false), "the picture's turn");
}

bool start_panel() {
  ESP_LOGI(tag, "starting the panel");
  free_buffers = xSemaphoreCreateCountingStatic(buffers, buffers, &free_buffers_block);
  if (!start_scan_pulse()) return false;
  // Written out: the driver's own macros for these two are C, with members out of C++'s order.
  spi_bus_config_t bus{};
  bus.sclk_io_num     = panel_clock;
  bus.data0_io_num    = panel_data[0];
  bus.data1_io_num    = panel_data[1];
  bus.data2_io_num    = panel_data[2];
  bus.data3_io_num    = panel_data[3];
  bus.max_transfer_sz = most_bytes;
  if (!ok(spi_bus_initialize(panel_bus, &bus, SPI_DMA_CH_AUTO), "the panel's bus")) return false;
  esp_lcd_panel_io_spi_config_t io{};
  io.cs_gpio_num                   = panel_select;
  io.dc_gpio_num                   = GPIO_NUM_NC;
  io.spi_mode                      = 0;
  io.pclk_hz                       = panel_hz;
  io.trans_queue_depth             = pieces_queued;
  io.on_color_trans_done           = &piece_sent;
  io.lcd_cmd_bits                  = command_bits;
  io.lcd_param_bits                = parameter_bits;
  io.flags.quad_mode               = true;
  esp_lcd_panel_io_handle_t handle = nullptr;
  if (!ok(esp_lcd_new_panel_io_spi(panel_bus, &io, &handle), "the panel's io")) return false;
  co5300_vendor_config_t vendor{};
  vendor.init_cmds                = start_up;
  vendor.init_cmds_size           = std::size(start_up);
  vendor.flags.use_qspi_interface = 1;
  esp_lcd_panel_dev_config_t config{};
  config.reset_gpio_num = panel_reset;
  config.rgb_ele_order  = LCD_RGB_ELEMENT_ORDER_RGB;
  config.bits_per_pixel = bits_a_pixel;
  config.vendor_config  = &vendor;
  return ok(esp_lcd_new_panel_co5300(handle, &config, &panel), "the panel") &&
         ok(esp_lcd_panel_reset(panel), "the panel's reset") &&
         ok(esp_lcd_panel_init(panel), "the panel's start") &&
         turn_the_picture() &&
         ok(esp_lcd_panel_disp_on_off(panel, true), "the panel's light");
}

bool start_touch() {
  ESP_LOGI(tag, "starting the touch chip");
  i2c_master_bus_config_t bus{};
  bus.clk_source                = I2C_CLK_SRC_DEFAULT;
  bus.sda_io_num                = bus_data;
  bus.scl_io_num                = bus_clock;
  bus.i2c_port                  = I2C_NUM_0;
  i2c_master_bus_handle_t wires = nullptr;
  if (!ok(i2c_new_master_bus(&bus, &wires), "the touch chip's bus")) return false;
  esp_lcd_panel_io_i2c_config_t io{};
  io.dev_addr                      = ESP_LCD_TOUCH_IO_I2C_CST9217_ADDRESS;
  io.control_phase_bytes           = 1;
  io.lcd_cmd_bits                  = touch_command_bits;
  io.flags.disable_control_phase   = 1;
  io.scl_speed_hz                  = touch_bus_hz;
  esp_lcd_panel_io_handle_t handle = nullptr;
  if (!ok(esp_lcd_new_panel_io_i2c(wires, &io, &handle), "the touch chip's io")) return false;
  esp_lcd_touch_config_t config{};
  config.x_max              = across;
  config.y_max              = across;
  config.rst_gpio_num       = touch_reset;
  config.int_gpio_num       = touch_interrupt;
  config.flags.mirror_x     = 1;  // the chip counts from the other corner
  config.flags.mirror_y     = 1;
  config.interrupt_callback = &report_ready;
  return ok(esp_lcd_touch_new_i2c_cst9217(handle, &config, &touch), "the touch chip");
}

// The panel takes pairs: a piece begins at an even column and row and ends at an odd one.
void to_pairs(lv_event_t* event) {
  auto& area = *static_cast<lv_area_t*>(lv_event_get_param(event));
  area.x1 &= ~1;
  area.y1 &= ~1;
  area.x2 |= 1;
  area.y2 |= 1;
}

}  // namespace

void when_told(char letter, void (*run)()) {
  program_letter = letter;
  program_told   = run;
}

void when_told(char letter, void (*run)(std::string_view word)) {
  word_letter = letter;
  word_told   = run;
}

std::optional<wrist> wrist_told() { return wrist_is_told; }

void* extra_memory(std::size_t bytes, std::size_t alignment) {
  // A line of the data cache at least, so that two objects share none.
  return heap_caps_aligned_alloc(std::max(alignment, cache_line), bytes, MALLOC_CAP_SPIRAM);
}

void* own_memory(std::size_t bytes, std::size_t alignment) {
  return heap_caps_aligned_alloc(
    std::max(alignment, alignof(std::max_align_t)), bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT
  );
}

crui::duration since_start() {
  return crui::duration{static_cast<std::uint32_t>(esp_timer_get_time() / us_a_ms)};
}

std::uint32_t by_chance() { return esp_random(); }

std::size_t own_ram_free() { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA); }

// LVGL's own heap holds the widgets. What LVGL takes while it draws (a layer, a rotated text) is large and
// short-lived, and after a page of many widgets has gone the heap's free memory is in pieces too small for it:
// LVGL then writes through a null pointer. Pools of their own in the extra RAM give those a place. LVGL's
// allocator takes no pool larger than the one it was built for, so the room is several pools below that size.
constexpr std::size_t drawing_pool_bytes = 96 * 1024;
constexpr int drawing_pools              = 4;

bool add_drawing_pools() {
  for (int i = 0; i < drawing_pools; ++i) {
    void* room = extra_memory(drawing_pool_bytes, cache_line);
    if (room == nullptr || lv_mem_add_pool(room, drawing_pool_bytes) == nullptr) return false;
  }
  return true;
}

amoled_175::amoled_175(crui::application& app)
    : band_(in_own_memory<screen_band>()),
      started_(
        band_ != nullptr && add_drawing_pools() && start_button() && start_panel() && start_touch() &&
        start_sender()
      ),
      loop_{app, *this} {
  ESP_LOGI(tag, "%s", started_ ? "started" : "did not start");
}

void amoled_175::attach(crui::display& display) {
  // The panel wants a pixel's high byte first, so LVGL draws it that way.
  lv_display_set_color_format(display.raw(), LV_COLOR_FORMAT_RGB565_SWAPPED);
  shown_on = display.raw();
  listen_to_the_console();
  lv_display_add_event_cb(display.raw(), &to_pairs, LV_EVENT_INVALIDATE_AREA, nullptr);
  // LVGL looks every 10 ms whether there is something to draw or to move, not every 33 ms: the panel shows 60
  // frames a second, and a frame of pictures waits for the panel's scan itself. The pointer is still read at
  // LVGL's own pace, which its gestures are tuned for.
  lv_timer_set_period(lv_display_get_refr_timer(display.raw()), look_every_ms);
  lv_timer_set_period(lv_anim_get_timer(), look_every_ms);
}

void amoled_175::operator()(crui::area piece, std::span<const std::byte> pixels) {
  if (!started_) return;
  // A piece may have more lines than a buffer: it goes in parts.
  const std::size_t line = static_cast<std::size_t>(piece.width) * bytes_a_pixel;
  const int lines_a_part = std::max<int>(2, static_cast<int>(most_bytes / line) & ~1);
  for (int done = 0, lines = 0; done < piece.height; done += lines) {
    lines = lines_of_a_part(piece.y + done, std::min<int>(lines_a_part, piece.height - done), counter_turns_at);
    std::byte* buffer = free_buffer();
    std::memcpy(
      buffer,
      pixels.data() + static_cast<std::size_t>(done) * line,
      static_cast<std::size_t>(lines) * line
    );
    send({piece.x, piece.y + done, piece.width, lines}, buffer);
  }
}

bool send_the_screen() {
  if (sending_now.frame.empty()) return false;
  wait_for_the_sender();  // the frame is whole in the panel, and stays as it is until the next is handed over
  xSemaphoreGive(sender_rests);
  print_the_screen({sending_now.frame.data(), sending_now.stride});
  return true;
}

std::optional<int> pixel_shown(crui::point where) {
  if (sending_now.frame.empty() || where.x < 0 || where.y < 0 || where.x >= across || where.y >= across)
    return std::nullopt;
  wait_for_the_sender();  // as send_the_screen: the frame is whole and stays until the next is handed over
  xSemaphoreGive(sender_rests);
  const screen_lines shown{sending_now.frame.data(), sending_now.stride};
  return static_cast<int>(shown.pixel_at(static_cast<std::size_t>(where.y) * across + where.x));
}

constinit long long handed = 0;
long long frames_handed() { return handed; }

std::span<const std::byte> frame_shown() {
  if (sending_now.frame.empty()) return {};
  wait_for_the_sender();  // as send_the_screen
  xSemaphoreGive(sender_rests);
  return sending_now.frame;
}

void amoled_175::operator()(crui::drawn_lines lines) {
  if (!started_) return;
  wait_for_the_sender();
  ++handed;
  sending_now = lines;
  xSemaphoreGive(frame_waits);
}

void amoled_175::operator()(crui::area changed) {
  if (!started_ || frame_.empty()) return;
  const std::size_t line = static_cast<std::size_t>(changed.width) * bytes_a_pixel;
  for (int y = changed.y, lines = 0; y < changed.y + changed.height; y += lines) {
    lines = lines_of_a_part(y, std::min<int>(most_lines, changed.y + changed.height - y), counter_turns_at);
    std::byte* buffer = free_buffer();
    for (int row = 0; row < lines; ++row)
      std::memcpy(
        buffer + static_cast<std::size_t>(row) * line,
        frame_.data() + static_cast<std::size_t>(y + row) * stride_ +
          static_cast<std::size_t>(changed.x) * bytes_a_pixel,
        line
      );
    send({changed.x, y, changed.width, lines}, buffer);
  }
}

void amoled_175::operator()(std::span<const crui::placed_picture> pictures) {
  if (!started_) return;
  if (sender_rests != nullptr) wait_for_the_sender();
  wait_for_a_scan();
  ++handed;
  const std::size_t line = static_cast<std::size_t>(across) * bytes_a_pixel;
  for (int y = 0, lines = 0; y < across; y += lines) {
    lines = lines_of_a_part(y, std::min<int>(most_lines, across - y), counter_turns_at);
    std::byte* buffer = free_buffer();
    for (int row = 0; row < lines; ++row)
      compose_row(buffer + static_cast<std::size_t>(row) * line, y + row, pictures);
    send({0, y, across, lines}, buffer);
  }
  if (sender_rests != nullptr) xSemaphoreGive(sender_rests);
}

void amoled_175::shine(crui::percent light) {
  if (!started_) return;
  if (sender_rests != nullptr) wait_for_the_sender();
  ok(esp_lcd_panel_co5300_set_brightness(panel, static_cast<std::uint8_t>(light.value)), "the panel's brightness");
  if (sender_rests != nullptr) xSemaphoreGive(sender_rests);
}

// The button pulls its pin low while it is down. The loop looks every few milliseconds, which is longer than a
// contact bounces.
void amoled_175::read_the_button() {
  const bool down = gpio_get_level(button) == 0;
  if (!bezel_ || down == pressed_) return;
  pressed_ = down;
  if (down) bezel_.press();
  else bezel_.release();
}

void amoled_175::poll() {
  if (!started_) return;
  answer_the_console();
  read_the_button();
  if (!finger_ && !fingers_) return;
  if (told.down) {
    bool ended           = false;
    const crui::point at = told_at(esp_timer_get_time(), ended);
    if (told.two && fingers_) {
      const std::array<crui::point, 2> both{at, told_second_at(esp_timer_get_time())};
      fingers_.seen(ended ? std::span<const crui::point>{} : std::span<const crui::point>{both});
    } else {
      last_ = at;
      pass(!ended);
    }
    told.down = !ended;
    if (ended) std::printf("\nTOUCH-END\n");
    return;
  }
  const std::int64_t now = esp_timer_get_time();
  if (report_waits.exchange(false, std::memory_order_relaxed)) {
    reported_us_ = now;
    read_touch();
  } else if (down_ && now - reported_us_ > lifted_after_us) {
    // A finger that is down and no longer reported has lifted: the chip may not report the lift.
    pass(false);
  }
}

// One finger, as the program's panel takes it: a touch hears it as a report of one point or of none.
void amoled_175::feed_one(crui::point at, crui::contact state) {
  if (!fingers_) return static_cast<void>(finger_(at, state));
  const std::array<crui::point, 1> one{at};
  fingers_.seen(state == crui::pressed ? std::span<const crui::point>{one} : std::span<const crui::point>{});
}

// The chip's whole report, for a program whose panel follows two fingers. The chip may not give a report
// (no acknowledge): that is read as no finger, as a failed read is. A second finger ends what the rim was
// deciding: the press begins where the first finger came down, and both fingers are the panel's from then on.
void amoled_175::read_two_fingers() {
  std::array<std::uint8_t, report_bytes> raw{};
  const std::uint8_t high = touch_report_register >> report_register_shift;
  const std::uint8_t low  = touch_report_register & report_register_mask;
  const bool read =
    esp_lcd_panel_io_tx_param(touch->io, high, &low, 1) == ESP_OK &&
    (vTaskDelay(pdMS_TO_TICKS(report_pause_ms)), esp_lcd_panel_io_rx_param(touch->io, -1, raw.data(), raw.size())) == ESP_OK;
  const report_of_points report = read ? report_turned(points_of(raw, across), across) : report_of_points{};
  // How many fingers the chip hears, each time it changes: never where they are.
  if (report.count != fingers_heard) {
    fingers_heard = report.count;
    std::printf("\nTOUCH-FINGERS %u\n", static_cast<unsigned>(report.count));
  }
  if (report.count < report_points) {
    const bool touched = report.count > 0;
    if (touched) last_ = report.at[0];
    if (touched || down_) pass(touched);
    return;
  }
  if (rim_ == rim::undecided || rim_ == rim::turning) {
    if (rim_ == rim::undecided) fingers_.seen(std::span<const crui::point>{&began_, 1});
    rim_ = rim::pressing;
  }
  if (!down_) begin_a_press();
  down_ = true;
  rim_  = rim::pressing;
  last_ = report.at[0];
  fingers_.seen(report.points());
}

void amoled_175::read_touch() {
  if (fingers_) return read_two_fingers();
  // A read that fails leaves the chip with no point, which is a lifted finger.
  static_cast<void>(esp_lcd_touch_read_data(touch));
  esp_lcd_touch_point_data_t at{};
  std::uint8_t fingers = 0;
  const bool touched   = esp_lcd_touch_get_data(touch, &at, &fingers, 1) == ESP_OK && fingers > 0;
  if (touched) last_ = turned({std::clamp<int>(at.x, 0, across - 1), std::clamp<int>(at.y, 0, across - 1)}, across);
  pass(touched);
}

namespace {

// The rim: as wide as a finger's pad lies on the edge of the glass. A step of the bezel is 15 degrees, so
// a slide round the whole face is 24 steps.
constexpr int rim_width  = 48;
constexpr float rim_step = 15.0F;
constexpr float half_turn = 180.0F;

int from_the_middle(crui::point at) {
  return static_cast<int>(std::hypot(static_cast<float>(at.x - across / 2), static_cast<float>(at.y - across / 2)));
}
bool at_the_rim(crui::point at) { return from_the_middle(at) > across / 2 - rim_width; }

// Clockwise from the right, in degrees.
float angle_of(crui::point at) {
  return std::atan2(static_cast<float>(at.y - across / 2), static_cast<float>(at.x - across / 2)) * half_turn /
         std::numbers::pi_v<float>;
}

// The shorter way round from one angle to another.
float turned_by(float from, float to) {
  const float by = to - from;
  return by > half_turn ? by - 2 * half_turn : by < -half_turn ? by + 2 * half_turn : by;
}

}  // namespace

void amoled_175::begin_a_press() {
  rim_   = bezel_ && at_the_rim(last_) ? rim::undecided : rim::pressing;
  began_ = last_;
  angle_ = angle_of(last_);
}

// A press that begins at the rim is held back until it says what it is: it leaves the rim inward (a swipe
// from the edge, which the pointer then gets from where it began), it slides along the rim by a step (the
// bezel turns, and the pointer hears nothing), or it lifts (a tap).
void amoled_175::pass(bool touched) {
  if (touched && !down_) begin_a_press();
  down_ = touched;
  if (rim_ == rim::undecided || rim_ == rim::turning) return pass_at_the_rim();
  if (rim_ == rim::pressing) feed_one(last_, touched ? crui::pressed : crui::released);
  if (!touched) rim_ = rim::away;
}

void amoled_175::pass_at_the_rim() {
  const bool undecided = rim_ == rim::undecided;
  if (!down_) {
    if (undecided) feed_one(began_, crui::pressed), feed_one(began_, crui::released);
    rim_ = rim::away;
    return;
  }
  if (undecided && !at_the_rim(last_)) {
    rim_ = rim::pressing;
    feed_one(began_, crui::pressed), feed_one(last_, crui::pressed);
    return;
  }
  const int steps = static_cast<int>(turned_by(angle_, angle_of(last_)) / rim_step);
  if (steps == 0) return;
  rim_ = rim::turning;
  angle_ += static_cast<float>(steps) * rim_step;
  bezel_.turn(crui::counter{steps});
}

void amoled_175::wait(crui::duration due) const {
  // At least one tick, so that the idle task runs; at most the read period of a pointer.
  constexpr std::uint32_t longest_ms = 10;
  vTaskDelay(std::max<TickType_t>(1, pdMS_TO_TICKS(std::min(due.ms, longest_ms))));
}

}  // namespace board
