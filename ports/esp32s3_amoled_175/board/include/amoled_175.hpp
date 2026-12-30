#pragma once

// The Waveshare ESP32-S3-Touch-AMOLED-1.75 as an object of the program: a round AMOLED of 466 px
// (CO5300 on QSPI) and its touch panel (CST9217 on I2C).
//
//   crui::application app{{.clock = &board::since_start}};
//   board::amoled_175 panel{app};                      // starts the panel and the touch chip
//   crui::display* display = board::display_on(app, panel);   // null when the chip has no memory for it
//   crui::pointer finger{*display, panel};
//   ...
//   return app.run();
//
// The panel takes a piece of the screen and has sent it when the call returns. It wants a piece whose
// columns and rows start even and end odd, so the display rounds what it draws; give the band an even
// number of lines. This file names no function of ESP-IDF: they are in amoled_175.cpp.

#include <crui/crui.hpp>
#include <crui/encoder.hpp>
#include <crui/pointer.hpp>
#include <crui/touch.hpp>

#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <span>
#include <string_view>

namespace board {

// The panel across, in pixels.
inline constexpr int across = 466;

// Memory of the chip's extra RAM (8 MB), which the program's own memory has no room for: a frame, pictures.
// Null when there is none left. It is never given back.
void* extra_memory(std::size_t bytes, std::size_t alignment);

// An object of type T in the extra RAM, for the life of the program. T is left as it is made: no member is set.
template <class T>
T* in_extra_memory() {
  void* room = extra_memory(sizeof(T), alignof(T));
  return room != nullptr ? ::new (room) T : nullptr;
}

// Memory of the chip's own RAM, taken once at the start: for what is too large to be part of the program's image
// and too slow in the extra RAM, such as the band LVGL draws into. Null when there is none of that size.
void* own_memory(std::size_t bytes, std::size_t alignment);
template <class T>
T* in_own_memory() {
  void* room = own_memory(sizeof(T), alignof(T));
  return room != nullptr ? ::new (room) T : nullptr;
}

// The time since the chip started, for crui::application's clock.
crui::duration since_start();

// The bytes of the chip's own RAM that nothing holds now, of the part the radios and the drivers of a bus can
// take theirs from (what DMA reaches). The chip has about 8 KB more that only plain data can lie in, so a count
// of all its free RAM hides that this part is gone.
std::size_t own_ram_free();

// A number from the chip's source of noise. It is chance once Bluetooth or Wi-Fi runs.
std::uint32_t by_chance();

// The lines LVGL draws at a time. The chip's own RAM has one free piece of about 75 KB once the program is
// loaded, and a band of 80 lines takes 74.6 KB of it: a band in the extra RAM draws at half the speed.
inline constexpr int band_lines = 80;

// What the display of this board draws into, and what it slides pages and keeps frames with: each takes its
// size from the one before.
using screen_band   = crui::band<across, across, band_lines>;
using page_pictures = crui::pictures_for<screen_band>;
using whole_frames  = crui::kept_frames_for<screen_band>;

class amoled_175 {
 public:
  // Takes the band, starts the panel and the touch chip, and joins the application's loop. The band first: the
  // chip's own RAM has one piece of its size, and what starts later would cut it up.
  explicit amoled_175(crui::application& app);
  amoled_175(const amoled_175&)            = delete;
  amoled_175& operator=(const amoled_175&) = delete;

  // False when the panel or the touch chip did not start, or the chip had no memory for the band.
  explicit operator bool() const { return started_; }

  // What the board's display draws into. The panel has started.
  screen_band& band() pre(started_) { return *band_; }

  // Sends a piece of the screen to the panel.
  void operator()(crui::area piece, std::span<const std::byte> pixels);
  // For a frame: the area that changed is sent from the frame, whose lines are `stride` bytes apart.
  void operator()(crui::area changed);
  // A frame the display has drawn: its changed lines go out as the panel starts a scan, while the next is drawn.
  void operator()(crui::drawn_lines lines);
  // One whole screen made of pictures, sent as the panel starts a scan: what a slide of pages is shown with.
  void operator()(std::span<const crui::placed_picture> pictures);
  void shows(std::span<const std::byte> frame, std::size_t stride) {
    frame_ = frame, stride_ = stride;
  }

  // The display that shows this panel rounds what it draws to the panel's pairs of pixels.
  void attach(crui::display& display);
  void detach(crui::display&) {}

  // The pointer that the touch panel feeds.
  void attach(crui::pointer_feed feed) { finger_ = feed; }
  void detach(crui::pointer_feed feed) {
    if (finger_ == feed) finger_ = {};
  }

  // The touch that the touch panel feeds, when the program has one that follows two fingers: the panel then
  // reads the chip's whole report, and a second finger ends what the rim was deciding.
  void attach(crui::touch_feed feed) { fingers_ = feed; }
  void detach(crui::touch_feed feed) {
    if (fingers_ == feed) fingers_ = {};
  }

  // The bezel that the rim of the touch panel turns: a finger that slides along the edge of the round
  // face turns it, a step for each `rim_step` degrees, and such a finger is no press for the pointer. The button
  // BOOT presses it.
  void attach(crui::encoder_feed feed) { bezel_ = feed; }
  void detach(crui::encoder_feed feed) {
    if (bezel_ == feed) bezel_ = {};
  }

  // How bright the panel is, in percent of the brightest. It waits until the frame on its way has gone.
  void shine(crui::percent light) pre(light.value >= 0 && light.value <= 100);

  // Reads the touch panel, before each step of the application.
  void poll();
  // Lets the other tasks of the chip run until the next step is due.
  void wait(crui::duration due) const;

 private:
  void read_the_button();
  void read_touch();
  void read_two_fingers();
  void feed_one(crui::point at, crui::contact state);
  void begin_a_press();
  void pass(bool touched);
  void pass_at_the_rim();

  // What a press that began at the rim is: not known yet, a slide along the rim, or a press as any other.
  enum class rim : std::uint8_t { away, undecided, turning, pressing };
  rim rim_ = rim::away;
  crui::point began_{};
  float angle_ = 0;  // degrees, where the last step of the bezel was
  crui::encoder_feed bezel_{};
  bool pressed_ = false;  // the button of the board, which is the bezel's press

  std::int64_t reported_us_ = 0;  // when the touch chip last had a report
  std::span<const std::byte> frame_{};
  std::size_t stride_ = 0;
  crui::pointer_feed finger_{};
  crui::touch_feed fingers_{};
  crui::point last_{};
  bool down_         = false;
  screen_band* band_ = nullptr;  // before started_: it is taken first
  bool started_      = false;
  crui::in_loop<amoled_175> loop_;  // last: the board is complete when it joins
};

// A line of the console with this one letter runs `run`, in the task of the application's loop. One letter for
// a program: the lower-case letters s, c, r, t, p, a, w, n and l are the board's own. A test build starts its
// work with it, so that an image never starts a test by itself.
void when_told(char letter, void (*run)());
// The same for a line of the letter, a space and one word: `run` gets the word. A test build is told which of
// its tests to run with it.
void when_told(char letter, void (*run)(std::string_view word));

// Prints what the panel shows, at once: the whole frame the display handed over last, between the lines
// SCREEN-BEGIN and SCREEN-END, which tools/board_screen.py and tools/scenario_report.py read. It keeps no copy,
// so a program that never calls it pays nothing and one that does draws its frames as fast as before. It
// returns when the console took the lines, which is seconds for a full screen, and the application does not
// run meanwhile: a program whose time must not jump takes the time of the call off its clock. While pages
// slide as pictures it is the screen before the slide. False when no whole frame was handed over yet.
bool send_the_screen();

// A pixel of what the panel shows, as RGB565 packs it: read from the frame the display handed over last, with
// no copy. Nothing when no whole frame was handed over yet, or the point lies outside the panel.
std::optional<int> pixel_shown(crui::point where);

// The bytes of the frame the display handed over last, line after line, as the panel got them: empty when no
// whole frame was handed over yet. They stand until the application's next step.
std::span<const std::byte> frame_shown();
// How many frames the panel was handed since the start: whole frames LVGL drew, and frames of sliding pictures.
long long frames_handed();

// The display of the board, made once, with all the memory it works best with: the band in the chip's own RAM,
// the pictures and the frames in the extra RAM. Null when the panel did not start or the chip has no memory.
inline crui::display* display_on(
  crui::application& app, amoled_175& panel, crui::theme_styles look = {}
) {
  if (!panel) return nullptr;
  auto* pictures = in_extra_memory<page_pictures>();
  auto* frames   = in_extra_memory<whole_frames>();
  void* room     = extra_memory(sizeof(crui::display), alignof(crui::display));
  if (pictures == nullptr || frames == nullptr || room == nullptr) return nullptr;
  auto* display = ::new (room) crui::display{app, panel.band(), panel, look};
  display->slide_with(*pictures);
  display->keep_frames(*frames);
  return display;
}

}  // namespace board
