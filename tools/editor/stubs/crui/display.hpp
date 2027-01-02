#pragma once

// Editor stub of crui/display.hpp: the memory LVGL draws into, and the way to a panel.

#include <crui/application.hpp>
#include <crui/detail/theme_styles.hpp>
#include <crui/view.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace crui {

/// A rectangle of the screen, in pixels.
struct area {
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;
  friend constexpr bool operator==(area, area) = default;
};

/// A point of the screen, in pixels from its top left corner.
struct point {
  std::int32_t x = 0;
  std::int32_t y = 0;
  friend constexpr bool operator==(point, point) = default;
};

/// Memory for a whole screen of Width x Height pixels: constinit crui::frame<320, 240> frame;
template <std::int32_t Width, std::int32_t Height>
struct frame {
  static_assert(Width > 0 && Height > 0, "crui::frame<Width, Height>: both must be greater than 0");

  static constexpr std::int32_t width = Width;
  static constexpr std::int32_t height = Height;
  /// Bytes from one line to the next.
  static constexpr std::size_t stride = LV_DRAW_BUF_STRIDE(Width, LV_COLOR_FORMAT_NATIVE);

  /// The picture: `height` lines of `stride` bytes, in LVGL's color format.
  std::span<const std::byte> bytes() const { __builtin_unreachable(); }

  std::byte memory[1]{};
};

/// Memory for `Lines` lines of a screen of Width x Height pixels.
template <std::int32_t Width, std::int32_t Height, std::int32_t Lines>
struct band {
  static_assert(Width > 0 && Height > 0, "crui::band<Width, Height, Lines>: the screen must be larger than 0");
  static_assert(Lines >= 1 && Lines <= Height,
                "crui::band<Width, Height, Lines>: Lines is the height of the band, from 1 to Height");

  static constexpr std::int32_t width = Width;
  static constexpr std::int32_t height = Height;
  static constexpr std::int32_t lines = Lines;

  std::byte memory[1]{};
};

/// Memory for `Count` pictures of Width x Height pixels, which a display slides pages with: display.slide_with(room).
template <std::int32_t Width, std::int32_t Height, std::size_t Count>
struct pictures {
  static_assert(Width > 0 && Height > 0, "crui::pictures<Width, Height, Count>: both must be greater than 0");
  static_assert(Count >= 2, "crui::pictures<Width, Height, Count>: a slide needs the page that leaves and the one that enters, so Count is at least 2");

  static constexpr std::int32_t width = Width;
  static constexpr std::int32_t height = Height;
  static constexpr std::size_t count = Count;

  std::byte memory[1]{};
};

/// A picture and where it stands on the screen, which may lie partly or wholly outside it.
struct placed_picture {
  std::span<const std::byte> pixels;
  std::size_t stride = 0;
  area where{};
};

/// A panel that can show pictures by itself: it is given the pictures of one whole screen.
template <class P>
concept picture_panel = std::is_class_v<P> && std::invocable<P&, std::span<const placed_picture>>;

/// Memory for a display that hands its panel whole frames: display.keep_frames(room).
template <std::int32_t Width, std::int32_t Height>
struct kept_frames {
  static_assert(Width > 0 && Height > 0, "crui::kept_frames<Width, Height>: both must be greater than 0");

  static constexpr std::int32_t width = Width;
  static constexpr std::int32_t height = Height;

  std::byte memory[1]{};
};

/// The memory of a screen, which says how large the screen is: a crui::frame or a crui::band.
template <class S>
concept screen_memory = requires {
  { S::width } -> std::convertible_to<std::int32_t>;
  { S::height } -> std::convertible_to<std::int32_t>;
  sizeof(S::memory);
};

/// The room for the whole frames of the screen that `Screen` is the memory of.
template <screen_memory Screen>
using kept_frames_for = kept_frames<Screen::width, Screen::height>;
/// The room for the pictures of the screen that `Screen` is the memory of: two, for a slide.
template <screen_memory Screen, std::size_t Count = 2>
using pictures_for = pictures<Screen::width, Screen::height, Count>;

/// The lines of a frame that changed: `count` whole lines from line `first` of `frame`, the whole screen.
struct drawn_lines {
  std::span<const std::byte> frame;
  std::size_t stride = 0;
  std::int32_t first = 0;
  std::int32_t count = 0;
};

/// A panel that takes a frame in one piece: it is called once for each frame LVGL has drawn.
template <class P>
concept whole_frame_panel = std::is_class_v<P> && std::invocable<P&, drawn_lines>;

/// An object that is told which part of a frame changed.
template <class P>
concept frame_panel = std::is_class_v<P> && std::invocable<P&, area>;

/// An object that is given a piece of the screen.
template <class P>
concept band_panel = std::is_class_v<P> && std::invocable<P&, area, std::span<const std::byte>>;

class display;

/// A panel told which display shows it: attach(display&) and detach(display&).
template <class P>
concept attached_panel = requires(P& p, display& d) {
  p.attach(d);
  p.detach(d);
};

/// A panel that can hide and show itself, such as a window.
template <class P>
concept hideable_panel = requires(P& p) {
  p.hide();
  p.show();
};

/// A display. Declare it after the application; mount a tree on its screen().
class display {
 public:
  /// No panel: the picture stays in the frame. `look` is a theme, such as crui::signal::dark.
  template <std::int32_t W, std::int32_t H>
  display(application&, frame<W, H>& memory, theme_styles look = {}) {}

  /// A panel function: void changed(crui::area) is told which part of the frame is new.
  template <std::int32_t W, std::int32_t H>
  display(application& app, frame<W, H>& memory, void (*changed)(area), theme_styles look = {}) {}

  /// A panel object, called as changed(crui::area). The display keeps a pointer to it.
  template <std::int32_t W, std::int32_t H, frame_panel P>
  display(application& app, frame<W, H>& memory, P& panel, theme_styles look = {}) {}

  /// A band: void send(crui::area, std::span<const std::byte>) gets each piece of the screen.
  template <std::int32_t W, std::int32_t H, std::int32_t L>
  display(application&, band<W, H, L>& memory, void (*send)(area, std::span<const std::byte>),
          theme_styles look = {}) {}

  /// A band with a panel object. The display keeps a pointer to it.
  template <std::int32_t W, std::int32_t H, std::int32_t L, band_panel P>
  display(application&, band<W, H, L>& memory, P& panel, theme_styles look = {}) {}

  display(const display&) = delete;
  display& operator=(const display&) = delete;
  ~display();

  /// The screen that is shown: crui::mount<ui>(display.screen()).
  obj screen() const;
  std::int32_t width() const;
  std::int32_t height() const;
  /// The LVGL display, for code that still calls the C API.
  lv_display_t* raw() const;
  /// Whether anyone can see the display. While it is not, LVGL draws nothing.
  bool visible() const noexcept;
  /// What the platform says: its window was hidden or minimised (false), shown or restored (true).
  void set_visible(bool now);
  /// Gives the display memory for pictures: pages of a crui::shown then slide as pictures, shown by a panel that
  /// takes pictures or laid into the display's own frame.
  template <std::int32_t W, std::int32_t H, std::size_t N>
  void slide_with(pictures<W, H, N>& room) {}
  /// Whether page changes can slide as pictures here.
  bool slides_pictures() const noexcept;
  /// How many screens of pictures the display has shown: a page change that added none was drawn by LVGL.
  unsigned pictures_shown() const noexcept;
  /// Gives the display memory for whole frames: the panel then gets each frame in one piece, if it takes them.
  template <std::int32_t W, std::int32_t H>
  void keep_frames(kept_frames<W, H>& room) {}
  /// Asks the panel to hide or show itself; a panel that cannot only changes visible().
  void hide();
  void show();

  /// The display follows `state`: the theme of its value is the display's theme, and when it changes every widget
  /// of the display is restyled in place. The themes are indexed by the enumerators of the state's enum in order:
  /// display.follow(mode, {crui::signal::day, crui::signal::dark}). The themes have one shape.
  template <class S, std::size_t N>
    requires std::is_enum_v<typename S::value_type>
  void follow(const S& state, const theme_styles (&themes)[N]) {}
};

/// The display a widget is on. The widget must be on a crui::display.
display& display_of(obj widget);

/// Does the waiting work now, such as the switch of a crui::shown node whose state changed.
inline void settle() {}

}  // namespace crui
