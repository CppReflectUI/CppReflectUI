#pragma once

// editor-check: skip, it needs SDL2, which the window examples find in CMake
//
// A desktop window for a CppReflectUI program, written with SDL2. It joins the application's
// loop, shows a crui::frame as the panel of a display, and feeds its mouse to a crui::pointer.
// The application does not know SDL; it gets the same crui::display and crui::pointer as on a
// device or in a browser page.
//
//   constinit crui::frame<320, 240> frame;
//   crui::application app{crui::host};
//   platform::sdl_window window{app, "Speed", frame};   // joins the application's loop
//   crui::display display{app, frame, window};            // the window shows the frame
//   crui::pointer mouse{display, window};                 // the window's mouse feeds it
//   crui::encoder wheel{display, window};                 // and its wheel an encoder, if the program has one:
//                                                         // a notch is a step, the middle button its button
//   crui::touch fingers{display, window};                 // or the mouse and the trackpad feed two fingers:
//                                                         // holding Option while dragging adds a second finger
//                                                         // across the middle of the window, and two fingers
//                                                         // on the trackpad are two fingers of the panel
//   ...
//   return app.run();                                   // closing the window ends it
//
// A close request ends run() unless the program decides otherwise: window.on_close(&decide),
// where decide() returns platform::close::quit, ::ignore or ::hide. window.hide() and
// window.show() keep the display, its trees and their state; a hidden window gets no input,
// its display draws nothing, and run() goes on.
//
// window.on_key(&pressed) tells a function which key of the keyboard went down, and
// window.shine(30 * crui::pct) darkens the picture as a panel does with less light.

#include <crui/application.hpp>
#include <crui/display.hpp>
#include <crui/encoder.hpp>
#include <crui/pointer.hpp>
#include <crui/touch.hpp>
#include <crui/units.hpp>

#include <SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace platform {

// What a close request of the window does.
enum class close { quit, ignore, hide };

// The SDL texture format that holds the frame's bytes as they are, from the bytes of a pixel.
template <std::size_t BytesPerPixel>
consteval std::uint32_t texture_format() {
  static_assert(
    BytesPerPixel == 2 || BytesPerPixel == 3 || BytesPerPixel == 4,
    "the window shows a frame of 16, 24 or 32 bits a pixel"
  );
  if constexpr (BytesPerPixel == 2) return SDL_PIXELFORMAT_RGB565;
  if constexpr (BytesPerPixel == 3) return SDL_PIXELFORMAT_BGR24;
  return SDL_PIXELFORMAT_ARGB8888;
}

// The longest wait between two steps: a mouse event waits at most this long.
inline constexpr std::uint32_t longest_wait_ms = 10;

template <std::int32_t Width, std::int32_t Height>
class sdl_window {
  crui::application& app_;
  const crui::frame<Width, Height>& frame_;
  SDL_Window* window_     = nullptr;
  SDL_Renderer* renderer_ = nullptr;
  SDL_Texture* texture_   = nullptr;
  crui::display* display_ = nullptr;
  crui::pointer_feed mouse_{};
  crui::encoder_feed wheel_{};
  crui::touch_feed fingers_{};
  bool mirrored_ = false;  // the second finger of an Option-drag is down
  std::array<SDL_FingerID, crui::touch<>::fingers>
    pad_ids_{};                                          // the trackpad's fingers that touch,
  std::array<bool, crui::touch<>::fingers> pad_used_{};  // and which place of the panel each has
  float turned_ =
    0;  // what the wheel turned and no whole step took yet: a trackpad sends parts of a notch
  close (*on_close_)()  = nullptr;
  void (*on_key_)(char) = nullptr;
  crui::in_loop<sdl_window> loop_;  // last: the window is complete when it joins

  static constexpr std::size_t pixel_bytes =
    crui::frame<Width, Height>::stride / static_cast<std::size_t>(Width);

  void close_requested() {
    switch (on_close_ != nullptr ? on_close_() : close::quit) {
      case close::quit:
        app_.quit();
        break;
      case close::hide:
        hide();
        break;
      case close::ignore:
        break;
    }
  }

  void visible(bool now) {
    if (display_ != nullptr) display_->set_visible(now);
  }

  void present() {
    SDL_RenderClear(renderer_);
    SDL_RenderCopy(renderer_, texture_, nullptr, nullptr);
    SDL_RenderPresent(renderer_);
  }

  // Of the keys only those that are a character of ASCII are told, once for each press.
  void key_event(const SDL_Event& e) {
    constexpr SDL_Keycode first = ' ', last = '~';
    if (e.type != SDL_KEYDOWN || e.key.repeat != 0 || on_key_ == nullptr) return;
    const SDL_Keycode key = e.key.keysym.sym;
    if (key >= first && key <= last) on_key_(static_cast<char>(key));
  }

  void window_event(const SDL_WindowEvent& e) {
    if (e.event == SDL_WINDOWEVENT_CLOSE) close_requested();
    if (e.event == SDL_WINDOWEVENT_HIDDEN || e.event == SDL_WINDOWEVENT_MINIMIZED) visible(false);
    if (e.event == SDL_WINDOWEVENT_SHOWN || e.event == SDL_WINDOWEVENT_RESTORED) visible(true);
  }

  // The second finger of an Option-drag lies across the middle of the window from the mouse.
  crui::point across_the_middle(crui::point at) const {
    return {Width - 1 - at.x, Height - 1 - at.y};
  }

  // The mouse as the first finger, and with Option held as the second too.
  void mouse_as_fingers(const SDL_Event& e) {
    constexpr std::size_t first = 0, second = 1;
    static_assert(crui::touch<>::fingers > second, "an Option-drag needs two fingers");
    const bool is_button = e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP;
    if (!is_button && e.type != SDL_MOUSEMOTION) return;
    if (is_button && e.button.button != SDL_BUTTON_LEFT) return;
    const crui::point at =
      is_button ? crui::point{e.button.x, e.button.y} : crui::point{e.motion.x, e.motion.y};
    const bool held =
      is_button ? e.type == SDL_MOUSEBUTTONDOWN : (e.motion.state & SDL_BUTTON_LMASK) != 0;
    const bool both = held && (SDL_GetModState() & KMOD_ALT) != 0;
    if (held) static_cast<void>(fingers_(first, at, crui::pressed));
    if (both) static_cast<void>(fingers_(second, across_the_middle(at), crui::pressed));
    if (!both && mirrored_)
      static_cast<void>(fingers_(second, across_the_middle(at), crui::released));
    mirrored_ = both;
    if (!held && e.type == SDL_MOUSEBUTTONUP)
      static_cast<void>(fingers_(first, at, crui::released));
  }

  // Two fingers of the trackpad: the pad's own coordinates (0 to 1) taken as places in the window. A finger
  // takes the first free place of the panel while it touches.
  void trackpad_event(const SDL_Event& e) {
    if (!fingers_ ||
        (e.type != SDL_FINGERDOWN && e.type != SDL_FINGERUP && e.type != SDL_FINGERMOTION))
      return;
    std::size_t number = pad_ids_.size();
    for (std::size_t i = 0; i < pad_ids_.size(); ++i)
      if (pad_used_[i] && pad_ids_[i] == e.tfinger.fingerId) number = i;
    if (number == pad_ids_.size() && e.type == SDL_FINGERDOWN)
      for (std::size_t i = pad_ids_.size(); i-- > 0;)
        if (!pad_used_[i]) number = i;
    if (number == pad_ids_.size())
      return;  // a third finger, or a finger that began before the panel
    const bool down   = e.type != SDL_FINGERUP;
    pad_ids_[number]  = e.tfinger.fingerId;
    pad_used_[number] = down;
    const crui::point at{
      static_cast<std::int32_t>(e.tfinger.x * Width),
      static_cast<std::int32_t>(e.tfinger.y * Height)
    };
    static_cast<void>(fingers_(number, at, down ? crui::pressed : crui::released));
  }

  void mouse_event(const SDL_Event& e) {
    if (fingers_) return mouse_as_fingers(e);
    if (!mouse_) return;
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT)
      static_cast<void>(mouse_({e.button.x, e.button.y}, crui::pressed));
    if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT)
      static_cast<void>(mouse_({e.button.x, e.button.y}, crui::released));
    if (e.type == SDL_MOUSEMOTION)
      static_cast<void>(mouse_(
        {e.motion.x, e.motion.y},
        (e.motion.state & SDL_BUTTON_LMASK) != 0 ? crui::pressed : crui::released
      ));
  }

  // A notch of the wheel towards the user is one step clockwise.
  void wheel_event(const SDL_Event& e) {
    if (!wheel_) return;
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_MIDDLE)
      static_cast<void>(wheel_.press());
    if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_MIDDLE)
      static_cast<void>(wheel_.release());
    if (e.type != SDL_MOUSEWHEEL) return;
    turned_ -= e.wheel.preciseY;
    const auto steps = static_cast<std::int32_t>(turned_);
    turned_ -= static_cast<float>(steps);
    if (steps != 0) static_cast<void>(wheel_.turn(crui::counter{steps}));
  }

 public:
  sdl_window(crui::application& app, const char* title, const crui::frame<Width, Height>& frame)
      : app_(app), frame_(frame), loop_(app, *this) {
    SDL_Init(SDL_INIT_VIDEO);
    window_ = SDL_CreateWindow(
      title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, Width, Height, SDL_WINDOW_RESIZABLE
    );
    renderer_ = SDL_CreateRenderer(window_, -1, 0);
    SDL_RenderSetLogicalSize(
      renderer_, Width, Height
    );  // mouse positions come in pixels of the frame
    texture_ = SDL_CreateTexture(
      renderer_, texture_format<pixel_bytes>(), SDL_TEXTUREACCESS_STREAMING, Width, Height
    );
  }
  sdl_window(crui::application&&, const char*, const crui::frame<Width, Height>&) = delete;
  sdl_window(const sdl_window&)                                                   = delete;
  sdl_window& operator=(const sdl_window&)                                        = delete;
  ~sdl_window() {
    SDL_DestroyTexture(texture_);
    SDL_DestroyRenderer(renderer_);
    SDL_DestroyWindow(window_);
    SDL_Quit();
  }

  // Whether the window could be opened.
  explicit operator bool() const { return texture_ != nullptr; }

  // What a key of the keyboard does: `pressed` gets its letter, in lower case.
  void on_key(void (*pressed)(char)) { on_key_ = pressed; }

  // How much light the panel makes: the window shows its frame that much darker.
  void shine(crui::percent light) pre(light.value >= 0 && light.value <= 100) {
    constexpr int full = 255;
    const auto share   = static_cast<std::uint8_t>(light.value * full / 100);
    SDL_SetTextureColorMod(texture_, share, share, share);
    present();
  }

  // What a close request does, instead of ending run().
  void on_close(close (*decide)()) { on_close_ = decide; }

  // Hides the window, or shows it again. Its display, trees and state stay.
  void hide() {
    SDL_HideWindow(window_);
    visible(false);
  }
  void show() {
    SDL_ShowWindow(window_);
    visible(true);
  }
  bool shown() const { return (SDL_GetWindowFlags(window_) & SDL_WINDOW_HIDDEN) == 0; }

  // The display calls this when LVGL has drawn `changed`: the window shows it.
  void operator()(crui::area changed) {
    const SDL_Rect r{changed.x, changed.y, changed.width, changed.height};
    const std::byte* first = frame_.bytes().data() +
                             static_cast<std::size_t>(changed.y) * frame_.stride +
                             static_cast<std::size_t>(changed.x) * pixel_bytes;
    SDL_UpdateTexture(texture_, &r, first, static_cast<int>(frame_.stride));
    present();
  }

  // The display and the pointer that the window serves.
  void attach(crui::display& d) { display_ = &d; }
  void detach(crui::display&) { display_ = nullptr; }
  void attach(crui::pointer_feed feed) { mouse_ = feed; }
  void detach(crui::pointer_feed feed) {
    if (mouse_ == feed) mouse_ = {};
  }
  void attach(crui::touch_feed feed) { fingers_ = feed; }
  void detach(crui::touch_feed feed) {
    if (fingers_ == feed) fingers_ = {};
  }
  void attach(crui::encoder_feed feed) { wheel_ = feed; }
  void detach(crui::encoder_feed feed) {
    if (wheel_ == feed) wheel_ = {};
  }

  // The application's loop: SDL's events before each step.
  void poll() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT) close_requested();
      if (e.type == SDL_WINDOWEVENT) window_event(e.window);
      mouse_event(e);
      trackpad_event(e);
      wheel_event(e);
      key_event(e);
    }
  }

  // Waits until the application's next step is due, or an event comes.
  void wait(crui::duration due) const {
    SDL_WaitEventTimeout(nullptr, static_cast<int>(std::min(due.ms, longest_wait_ms)));
  }
};

}  // namespace platform
