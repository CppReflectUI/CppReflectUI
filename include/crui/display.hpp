#pragma once

// A display: the memory LVGL draws into, and how the pixels reach a panel.
//
//   constinit crui::frame<320, 240> frame;          // memory for the whole screen
//
//   crui::application app;
//   crui::display display{app, frame};              // no panel: the picture stays in the frame
//   crui::display display{app, frame, &changed};    // void changed(crui::area)
//
//   constinit crui::band<320, 240, 24> band;        // memory for 24 lines of a 320 x 240 screen
//   crui::display display{app, band, &send};        // void send(crui::area, std::span<const std::byte>)
//
// A frame holds the current picture at all times. LVGL draws each change in place and
// then names the area that changed; a panel with its own memory copies that area from
// the frame. A band saves memory: LVGL draws the screen piece by piece and hands over
// each piece, which must be sent before the call returns.
//
// The panel is a function, or a named object that can be called the same way. The
// display keeps a pointer to the object, so a temporary is rejected. A transfer that
// finishes after the call returns is not supported yet.
//
// display.screen() is the screen that is shown: mount a tree on it. The display is
// deleted when the object ends, so declare it after the application.
//
// Visible. A platform tells the display when its window is hidden, minimised, shown or
// restored: display.set_visible(false). A display that is not visible draws nothing, and
// draws its whole screen once when it is visible again. display.hide() and display.show()
// ask the panel to hide or show itself when it can (a window); a panel that cannot, such
// as a function, only changes the display's own state. crui::display_of(widget) is the
// display a widget is on. A display that a crui::screen_rest has put out (crui/screen_rest.hpp)
// is not visible either, whatever the platform says meanwhile.

#include <crui/application.hpp>
#include <crui/detail/deferred.hpp>
#include <crui/detail/enumerators.hpp>
#include <crui/detail/lvgl_look.hpp>
#include <crui/detail/theme_styles.hpp>
#include <crui/detail/watch.hpp>
#include <crui/state.hpp>
#include <crui/view.hpp>

#include <lvgl/lvgl.h>

#include <array>
#include <concepts>
#include <cstddef>
#include <meta>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>

namespace crui {

// A rectangle of the screen, in pixels.
struct area {
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;
  friend constexpr bool operator==(area, area) = default;
};

// A point of the screen, in pixels from its top left corner.
struct point {
  std::int32_t x = 0;
  std::int32_t y = 0;
  friend constexpr bool operator==(point, point) = default;
};

namespace detail {

// The bytes of one line of `Width` pixels in the color format LVGL is built for.
template <std::int32_t Width>
inline constexpr std::size_t line_bytes = LV_DRAW_BUF_STRIDE(Width, LV_COLOR_FORMAT_NATIVE);

// The bytes LVGL asks for to draw `Lines` lines of `Width` pixels.
template <std::int32_t Width, std::int32_t Lines>
inline constexpr std::size_t draw_bytes = LV_DRAW_BUF_SIZE(Width, Lines, LV_COLOR_FORMAT_NATIVE);

}  // namespace detail

// Memory for a whole screen of Width x Height pixels.
template <std::int32_t Width, std::int32_t Height>
struct frame {
  static_assert(Width > 0 && Height > 0, "crui::frame<Width, Height>: both must be greater than 0");

  static constexpr std::int32_t width = Width;
  static constexpr std::int32_t height = Height;
  static constexpr std::size_t stride = detail::line_bytes<Width>;  // bytes from one line to the next

  // The picture: `height` lines of `stride` bytes, in LVGL's color format.
  std::span<const std::byte> bytes() const { return {memory, stride * static_cast<std::size_t>(Height)}; }

  alignas(LV_DRAW_BUF_ALIGN) std::byte memory[detail::draw_bytes<Width, Height>]{};
};

// Memory for `Lines` lines of a screen of Width x Height pixels.
template <std::int32_t Width, std::int32_t Height, std::int32_t Lines>
struct band {
  static_assert(Width > 0 && Height > 0, "crui::band<Width, Height, Lines>: the screen must be larger than 0");
  static_assert(Lines >= 1 && Lines <= Height,
                "crui::band<Width, Height, Lines>: Lines is the height of the band, from 1 to Height");

  static constexpr std::int32_t width = Width;
  static constexpr std::int32_t height = Height;
  static constexpr std::int32_t lines = Lines;

  alignas(LV_DRAW_BUF_ALIGN) std::byte memory[detail::draw_bytes<Width, Lines>]{};
};

// Memory for `Count` pictures of Width x Height pixels. A display that has it slides pictures of the pages of a
// crui::shown instead of the pages, when its panel can show them: display.slide_with(room). It has no initializer,
// so that a board can place it in memory that is not loaded with the program.
template <std::int32_t Width, std::int32_t Height, std::size_t Count>
struct pictures {
  static_assert(Width > 0 && Height > 0, "crui::pictures<Width, Height, Count>: both must be greater than 0");
  static_assert(Count >= 2, "crui::pictures<Width, Height, Count>: a slide needs the page that leaves and the one that enters, so Count is at least 2");

  static constexpr std::int32_t width = Width;
  static constexpr std::int32_t height = Height;
  static constexpr std::size_t count = Count;

  alignas(LV_DRAW_BUF_ALIGN) std::byte memory[Count][detail::draw_bytes<Width, Height>];
};

// A picture and where it stands: `where` is its place on the screen, which may lie partly or wholly outside it.
// The pixels are lines of `stride` bytes, in the display's color format.
struct placed_picture {
  std::span<const std::byte> pixels;
  std::size_t stride = 0;
  area where{};
};

// A panel that can show pictures by itself: it is given the pictures of one whole screen, the later over the
// earlier, and what no picture covers is black. LVGL draws nothing for such a screen.
template <class P>
concept picture_panel = std::is_class_v<P> && std::invocable<P&, std::span<const placed_picture>>;

namespace detail {

// What a display has for sliding pictures: the memory, and the panel that shows them.
struct picture_room {
  std::byte* memory = nullptr;
  std::size_t each = 0;  // bytes of one picture
  std::int32_t width = 0;
  std::int32_t height = 0;
  std::size_t count = 0;
  void (*show)(void* panel, const placed_picture* pictures, std::size_t count) = nullptr;  // no span: its type costs every file
  void* panel = nullptr;
  const void* user = nullptr;  // the node that slides pictures now, or null
  bool muted = false;          // while pictures are shown, what LVGL draws does not reach the panel
  unsigned shown = 0;          // screens of pictures handed over since the display was made
  // A display that lays the pictures into its own frame lays them again after a refresh in which LVGL drew, because
  // LVGL draws what was marked before the slide into that same frame. `spoiled` says that it drew, `again` is how
  // the display asks the node that slides for the pictures, and `relays` that the display does so.
  bool relays = false;
  bool spoiled = false;
  void (*again)(const void* user) = nullptr;
  void (*start)(void* panel) = nullptr;  // run once by slide_with(), or null
};

// What of `p` lies on a screen `width` wide, as the first column and the one after the last.
struct picture_span {
  std::int32_t from;
  std::int32_t to;
};
inline picture_span on_the_screen(std::int32_t at, std::int32_t size, std::int32_t limit) {
  return {at < 0 ? 0 : at, at + size > limit ? limit : at + size};
}

// Lays one picture into a frame of `stride` bytes a line and `pixel` bytes a pixel: the part that lies on it.
inline void lay_picture(std::byte* frame, std::size_t stride, std::int32_t width, std::int32_t height, std::size_t pixel,
                        const placed_picture& p) {
  const picture_span columns = on_the_screen(p.where.x, p.where.width, width);
  const picture_span lines = on_the_screen(p.where.y, p.where.height, height);
  if (columns.from >= columns.to) return;
  const std::size_t bytes = static_cast<std::size_t>(columns.to - columns.from) * pixel;
  for (std::int32_t y = lines.from; y < lines.to; ++y)
    std::memcpy(frame + static_cast<std::size_t>(y) * stride + static_cast<std::size_t>(columns.from) * pixel,
                p.pixels.data() + static_cast<std::size_t>(y - p.where.y) * p.stride +
                    static_cast<std::size_t>(columns.from - p.where.x) * pixel,
                bytes);
}

}  // namespace detail

// Memory for a display that hands its panel whole frames: display.keep_frames(room). LVGL draws a frame in
// bands, and a panel that is sent each band as it is drawn shows a frame over several of its scans, so that what
// moves is seen torn. A display with this room puts the bands into a frame of its own and hands the panel the
// lines that changed once the frame is drawn, if the panel is a crui::whole_frame_panel. Two frames take turns,
// so that the panel may send one while the next is drawn. It has no initializer, so that a board can place it
// in memory that is not loaded with the program.
template <std::int32_t Width, std::int32_t Height>
struct kept_frames {
  static_assert(Width > 0 && Height > 0, "crui::kept_frames<Width, Height>: both must be greater than 0");

  static constexpr std::int32_t width = Width;
  static constexpr std::int32_t height = Height;

  alignas(LV_DRAW_BUF_ALIGN) std::byte memory[2][detail::draw_bytes<Width, Height>];
  bool drawn_whole[static_cast<std::size_t>(Height)];
};

// The memory of a screen, which says how large the screen is: a crui::frame or a crui::band.
template <class S>
concept screen_memory = requires {
  { S::width } -> std::convertible_to<std::int32_t>;
  { S::height } -> std::convertible_to<std::int32_t>;
  sizeof(S::memory);
};

// The room for the whole frames, and for the pictures, of the screen that `Screen` is the memory of. The size
// is written once, where the screen is declared:
//
//   using screen = crui::band<board::across, board::across, board::band_lines>;
//   crui::kept_frames_for<screen> frames;
//   crui::pictures_for<screen> pictures;   // two: the page that leaves and the one that enters
template <screen_memory Screen>
using kept_frames_for = kept_frames<Screen::width, Screen::height>;
template <screen_memory Screen, std::size_t Count = 2>
using pictures_for = pictures<Screen::width, Screen::height, Count>;

// The lines of a frame that changed: `count` whole lines from line `first`. `frame` is the whole screen, lines
// of `stride` bytes in the display's color format; the panel may read it until it is called again.
struct drawn_lines {
  std::span<const std::byte> frame;
  std::size_t stride = 0;
  std::int32_t first = 0;
  std::int32_t count = 0;
};

// A panel that takes a frame in one piece: it is called once for each frame LVGL has drawn, and decides itself
// when the lines go out, such as at the start of its next scan. It returns from a call only when it no longer
// reads the frame of the call before.
template <class P>
concept whole_frame_panel = std::is_class_v<P> && std::invocable<P&, drawn_lines>;

namespace detail {

// Lines [from, to) of a screen: none when to <= from.
struct line_range {
  std::int32_t from = 0;
  std::int32_t to = 0;
  bool empty() const noexcept { return to <= from; }
  void add(std::int32_t first, std::int32_t count) noexcept {
    if (empty()) *this = {first, first + count};
    else *this = {first < from ? first : from, first + count > to ? first + count : to};
  }
};

// What a display has for whole frames: the two frames, and the panel that takes them. The frame drawn into
// lacks what the frame before changed, its stale lines, until a band covers them over the whole width or they
// are copied from the other frame: a frame that changes the whole screen copies nothing.
struct frame_keeper {
  std::byte* drawing = nullptr;  // null while the display has no room
  std::byte* other = nullptr;
  bool* drawn_whole = nullptr;   // for each line: a band of this frame covered it wholly
  std::size_t stride = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;
  std::size_t pixel = 0;         // bytes of one pixel
  line_range changed{};
  line_range stale{};
  void (*show)(void* panel, drawn_lines lines) = nullptr;
  void* panel = nullptr;


  // The stale lines among [from, to) were drawn over their whole width. A line that is not stale gets no mark:
  // repair() takes the marks off the stale lines only.
  void cover(std::int32_t from, std::int32_t to) noexcept {
    for (std::int32_t y = from < stale.from ? stale.from : from; y < to && y < stale.to; ++y) drawn_whole[y] = true;
  }

  void repair() noexcept {
    for (std::int32_t y = stale.from; y < stale.to; ++y) {
      const std::size_t at = static_cast<std::size_t>(y) * stride;
      if (!drawn_whole[y]) std::memcpy(drawing + at, other + at, stride);
      drawn_whole[y] = false;
    }
    stale = {};
  }

  // A band LVGL has drawn: `pixels` are its lines, `line` bytes apart.
  void keep(area piece, const std::byte* pixels, std::size_t line) noexcept {
    if (!stale.empty()) {
      if (piece.x == 0 && piece.width == width)
        cover(piece.y, piece.y + piece.height);
      else
        repair();
    }
    std::byte* to = drawing + static_cast<std::size_t>(piece.y) * stride + static_cast<std::size_t>(piece.x) * pixel;
    const std::size_t bytes = static_cast<std::size_t>(piece.width) * pixel;
    for (std::int32_t row = 0; row < piece.height; ++row)
      std::memcpy(to + static_cast<std::size_t>(row) * stride, pixels + static_cast<std::size_t>(row) * line, bytes);
    changed.add(piece.y, piece.height);
  }

  // The frame is drawn: the panel gets its changed lines, and the frames change places.
  void hand_over() {
    if (changed.empty()) return;
    if (!stale.empty()) repair();
    show(panel, {.frame = {drawing, stride * static_cast<std::size_t>(height)},
                 .stride = stride,
                 .first = changed.from,
                 .count = changed.to - changed.from});
    stale = changed;
    changed = {};
    std::byte* drawn = drawing;
    drawing = other;
    other = drawn;
  }
};

}  // namespace detail

// An object that is told which part of a frame changed.
template <class P>
concept frame_panel = std::is_class_v<P> && std::invocable<P&, area>;

// An object that is given a piece of the screen.
template <class P>
concept band_panel = std::is_class_v<P> && std::invocable<P&, area, std::span<const std::byte>>;

class display;

// A panel that can be told which display shows it, such as a window that reports when it
// is hidden: the display calls attach(*this) when it is made and detach(*this) when it ends.
template <class P>
concept attached_panel = requires(P& p, display& d) {
  p.attach(d);
  p.detach(d);
};

// A panel that can hide and show itself, such as a window.
template <class P>
concept hideable_panel = requires(P& p) {
  p.hide();
  p.show();
};

namespace detail {
struct display_access;
struct input_guard;  // crui/detail/input_guard.hpp

}  // namespace detail

class display {
 public:
  template <std::int32_t W, std::int32_t H>
  display(application&, frame<W, H>& memory, theme_styles look = detail::theme_of_the_program<W>())
      : display(W, H, memory.memory, LV_DISPLAY_RENDER_MODE_DIRECT) {
    use(look);
    room_.show = &lay_in_the_frame;
    room_.start = &lay_after_each_refresh;
    room_.panel = this;
  }

  template <std::int32_t W, std::int32_t H>
  display(application& app, frame<W, H>& memory, void (*changed)(area), theme_styles look = detail::theme_of_the_program<W>())
      : display(app, memory, look) {
    function_ = reinterpret_cast<void (*)()>(changed);
    call_ = &frame_function;
  }

  template <std::int32_t W, std::int32_t H, frame_panel P>
  display(application& app, frame<W, H>& memory, P& panel, theme_styles look = detail::theme_of_the_program<W>()) : display(app, memory, look) {
    object_ = &panel;
    call_ = &frame_object<P>;
    adopt(panel);
  }

  template <std::int32_t W, std::int32_t H, class P>
  display(application&, frame<W, H>&, P&&) = delete(
      "the panel of a frame is a function void(crui::area), or a named object that is called that "
      "way: it is told which area changed, and the pixels are in the frame. The display keeps a "
      "pointer to the object, so it cannot be a temporary");

  template <std::int32_t W, std::int32_t H, std::int32_t L>
  display(application&, band<W, H, L>& memory, void (*send)(area, std::span<const std::byte>),
          theme_styles look = detail::theme_of_the_program<W>())
      : display(W, H, memory.memory, LV_DISPLAY_RENDER_MODE_PARTIAL) {
    use(look);
    function_ = reinterpret_cast<void (*)()>(send);
    call_ = &band_function;
  }

  template <std::int32_t W, std::int32_t H, std::int32_t L, band_panel P>
  display(application&, band<W, H, L>& memory, P& panel, theme_styles look = detail::theme_of_the_program<W>())
      : display(W, H, memory.memory, LV_DISPLAY_RENDER_MODE_PARTIAL) {
    use(look);
    object_ = &panel;
    call_ = &band_object<P>;
    adopt(panel);
  }

  template <std::int32_t W, std::int32_t H, std::int32_t L, class P>
  display(application&, band<W, H, L>&, P&&) = delete(
      "the panel of a band is a function void(crui::area, std::span<const std::byte>), or a named "
      "object that is called that way: it is given each piece of the screen. The display keeps a "
      "pointer to the object, so it cannot be a temporary");

  display(const display&) = delete;
  display& operator=(const display&) = delete;

  ~display() {
    if (detach_ != nullptr) detach_(object_, *this);
    if (follower_.linked()) detail::watch_list::remove(follower_);
    visible_watchers_.detach_all();
    lv_display_delete(raw_);
    if (theme_ != nullptr) lv_theme_delete(theme_);
  }

  // The screen that is shown.
  obj screen() const { return obj{lv_display_get_screen_active(raw_)}; }

  std::int32_t width() const { return lv_display_get_horizontal_resolution(raw_); }
  std::int32_t height() const { return lv_display_get_vertical_resolution(raw_); }

  // The LVGL display, for code that still calls the C API.
  lv_display_t* raw() const { return raw_; }

  // Whether anyone can see the display. While it is not, LVGL draws nothing.
  bool visible() const noexcept { return visible_; }

  // What the platform says: its window was hidden or minimised (false), shown or restored
  // (true). Becoming visible draws the whole screen once.
  void set_visible(bool now) {
    shown_ = now;
    see_who_can_see();
  }

  // Gives the display memory for pictures. The pages of a crui::shown that fills the screen then slide as
  // pictures taken when the slide starts; what is on them stands still until the slide ends. A panel that is a
  // crui::picture_panel is handed the pictures. A display of a crui::frame whose panel is none lays them into
  // its frame itself and tells the panel that the whole frame changed, so a host and a test take the same way
  // as a board. A display of a crui::band needs such a panel. The room must outlive the display.
  template <std::int32_t W, std::int32_t H, std::size_t N>
  void slide_with(pictures<W, H, N>& room) {
    room_.memory = room.memory[0];
    room_.each = sizeof room.memory[0];
    room_.width = W;
    room_.height = H;
    room_.count = N;
    if (room_.start != nullptr) room_.start(room_.panel);
  }

  // Whether page changes can slide as pictures here: the display was given room, and it or its panel shows them.
  bool slides_pictures() const noexcept { return room_.memory != nullptr && room_.show != nullptr; }

  // How many screens of pictures the display has shown since it was made. A test reads it around a page change:
  // a change that added none was redrawn by LVGL.
  unsigned pictures_shown() const noexcept { return room_.shown; }

  // Gives the display memory for whole frames. A display that draws in a band then hands its panel each frame
  // in one piece, if the panel is a crui::whole_frame_panel: the panel gets no single band any more. The room
  // must outlive the display, and is as large as the display.
  template <std::int32_t W, std::int32_t H>
  void keep_frames(kept_frames<W, H>& room)
    pre(W == width() && H == height())
  {
    if (keeper_.show == nullptr) return;
    std::memset(room.memory, 0, sizeof room.memory);
    std::memset(room.drawn_whole, 0, sizeof room.drawn_whole);
    keeper_.drawing = room.memory[0];
    keeper_.other = room.memory[1];
    keeper_.drawn_whole = room.drawn_whole;
    keeper_.stride = lv_draw_buf_width_to_stride(static_cast<std::uint32_t>(W), lv_display_get_color_format(raw_));
    keeper_.width = W;
    keeper_.height = H;
    keeper_.pixel = lv_color_format_get_size(lv_display_get_color_format(raw_));
    lv_display_set_flush_cb(raw_, &drawn_into_a_frame);
    [[maybe_unused]] const auto* hands = lv_display_add_event_cb(raw_, &frame_drawn, LV_EVENT_REFR_READY, this);
    contract_assert(hands != nullptr);  // LVGL's heap is too small for a display
  }

  // Asks the panel to hide or show itself. A panel that cannot only changes visible().
  void hide() { hide_ != nullptr ? hide_(object_) : set_visible(false); }
  void show() { show_ != nullptr ? show_(object_) : set_visible(true); }

  // The display follows `state`: the theme of its value is the display's theme, and when the value
  // changes every widget of the display is restyled in place, with no allocation. The themes are
  // indexed by the enumerators of the state's enum in order:
  //
  //   constinit crui::state<crui::signal::mode> mode{crui::signal::mode::day};
  //   display.follow(mode, {crui::signal::day_with_type, crui::signal::dark_with_type});
  //   mode = crui::signal::mode::dark;
  //
  // The themes have one shape: the same widgets and parts in the same order (themes made by one
  // description, as Signal's are), since a style takes the place of another where it stands in a
  // widget's list. A violation of that ends the program here. The active screen and LVGL's three
  // layers are restyled; a screen that is not loaded keeps its theme until it is built again. Call
  // it once, before the screens are built, as a theme given to the constructor is.
  template <class S, std::size_t N>
    requires std::is_enum_v<typename S::value_type>
  void follow(const S& state, const theme_styles (&themes)[N])
    pre(N >= 2 && N <= detail::most_followed_themes)
    pre(N == detail::enumerator_count<typename S::value_type>)
    pre(!follower_.linked())
  {
    for (std::size_t i = 0; i < N; ++i) {
      followed_[i] = detail::theme_access::entries(themes[i]);
      contract_assert(detail::same_shape(followed_[0], followed_[i]));
    }
    contract_assert(current_ == nullptr || detail::same_shape(current_, followed_[0]));
    follower_.owner = this;
    follower_.source = &state;
    follower_.index_of = &index_of<S>;
    follower_.changed = &follow_changed;
    detail::graph_access::watchers(state).append(follower_);
    switch_to(index_of<S>(&state));
  }

 private:
  friend struct detail::display_access;

  // The screen is out, or lit again: a reason of its own beside what the platform says.
  void put_out(bool now) {
    out_ = now;
    see_who_can_see();
  }

  void see_who_can_see() {
    const bool now = shown_ && !out_;
    if (now == visible_) return;
    visible_ = now;
    draw_while(now);
    visible_watchers_.tell();
  }

  // How a hidden display stops drawing, and starts again when shown: the one place that
  // chooses the method, so that a setting can select another later (hiding the screen
  // object, docs/research/visibility.md). This one switches off marking. Hidden: what was
  // marked before is drawn now, then nothing new is marked, so LVGL draws nothing; a layout
  // change still wakes the refresh, which finds nothing to draw. Shown: the whole screen is
  // marked once.
  void draw_while(bool visible) {
    if (!visible) lv_refr_now(raw_);
    lv_display_enable_invalidation(raw_, visible);
    if (visible) lv_obj_invalidate(lv_display_get_screen_active(raw_));
  }

  template <class P>
  void adopt(P& panel) {
    if constexpr (hideable_panel<P>) {
      hide_ = &hide_panel<P>;
      show_ = &show_panel<P>;
    }
    if constexpr (picture_panel<P>) {
      room_.show = &show_pictures<P>;
      room_.start = nullptr;
      room_.panel = &panel;
    }
    if constexpr (whole_frame_panel<P>) {
      keeper_.show = &show_lines<P>;
      keeper_.panel = &panel;
    }
    if constexpr (attached_panel<P>) {
      detach_ = &detach_panel<P>;
      panel.attach(*this);
    }
  }

  display(std::int32_t width, std::int32_t height, std::span<std::byte> memory, lv_display_render_mode_t mode)
      : raw_(lv_display_create(width, height)) {
    contract_assert(raw_ != nullptr);  // LVGL's heap is too small for a display
    detail::start_lvgl_theme(raw_);
    lv_display_set_driver_data(raw_, this);
    lv_display_set_buffers(raw_, memory.data(), nullptr, static_cast<std::uint32_t>(memory.size()), mode);
    lv_display_set_flush_cb(raw_, &drawn);
    // Waiting work, such as the switch of a crui::shown node, is done before each refresh.
    [[maybe_unused]] const auto* drains = lv_display_add_event_cb(raw_, &detail::drain_deferred, LV_EVENT_REFR_START, nullptr);
    contract_assert(drains != nullptr);  // LVGL's heap is too small for a display
  }

  // How the display reaches each kind of panel. They are functions, not lambdas: GCC's
  // analyzer reports a null `this` in the function a lambda converts to.
  template <class P>
  static void hide_panel(void* p) {
    static_cast<P*>(p)->hide();
  }
  template <class P>
  static void show_panel(void* p) {
    static_cast<P*>(p)->show();
  }
  template <class P>
  static void detach_panel(void* p, display& d) {
    static_cast<P*>(p)->detach(d);
  }
  // Picture is a parameter so that the span's type is made for a panel that takes pictures, and in no other file.
  template <class P, class Picture = placed_picture>
  static void show_pictures(void* p, const Picture* pictures, std::size_t count) {
    (*static_cast<P*>(p))(std::span<const Picture>{pictures, count});
  }
  // From slide_with() of a display that lays pictures into its frame: after each refresh it looks whether LVGL drew.
  static void lay_after_each_refresh(void* self) {
    auto& d = *static_cast<display*>(self);
    if (d.room_.relays) return;
    d.room_.relays = true;
    [[maybe_unused]] const auto* lays = lv_display_add_event_cb(d.raw_, &lay_again, LV_EVENT_REFR_READY, self);
    contract_assert(lays != nullptr);  // LVGL's heap is too small for a display
  }
  static void lay_again(lv_event_t* e) {
    auto& room = static_cast<display*>(lv_event_get_user_data(e))->room_;
    const bool lay = room.spoiled && room.muted && room.user != nullptr;
    room.spoiled = false;
    if (lay) room.again(room.user);
  }
  // The pictures of one screen, laid into the frame: black where none lies, the later over the earlier.
  static void lay_in_the_frame(void* self, const placed_picture* pictures, std::size_t count) {
    auto& d = *static_cast<display*>(self);
    const lv_draw_buf_t* frame = lv_display_get_buf_active(d.raw_);
    const std::size_t pixel = lv_color_format_get_size(lv_display_get_color_format(d.raw_));
    auto* bytes = reinterpret_cast<std::byte*>(frame->data);
    std::memset(bytes, 0, static_cast<std::size_t>(frame->header.stride) * static_cast<std::size_t>(d.height()));
    for (std::size_t i = 0; i < count; ++i)
      detail::lay_picture(bytes, frame->header.stride, d.width(), d.height(), pixel, pictures[i]);
    if (d.call_ != nullptr) d.call_(d, {0, 0, d.width(), d.height()}, {});
  }
  template <class P>
  static void show_lines(void* p, drawn_lines lines) {
    (*static_cast<P*>(p))(lines);
  }
  static void frame_drawn(lv_event_t* e) { static_cast<display*>(lv_event_get_user_data(e))->keeper_.hand_over(); }
  static void frame_function(const display& self, area where, std::span<const std::byte>) {
    reinterpret_cast<void (*)(area)>(self.function_)(where);
  }
  template <class P>
  static void frame_object(const display& self, area where, std::span<const std::byte>) {
    (*static_cast<P*>(self.object_))(where);
  }
  static void band_function(const display& self, area where, std::span<const std::byte> pixels) {
    reinterpret_cast<void (*)(area, std::span<const std::byte>)>(self.function_)(where, pixels);
  }
  template <class P>
  static void band_object(const display& self, area where, std::span<const std::byte> pixels) {
    (*static_cast<P*>(self.object_))(where, pixels);
  }

  // Puts `look` after the theme the display has, and styles the screen with it. The
  // screen is still empty: a display is given its theme when it is made.
  void use(theme_styles look) {
    if (look.empty()) return;
    install(detail::theme_access::first(look));
  }

  // Makes the entries `next` the theme of the display: the first time as a theme of LVGL's, then by
  // swapping the styles of the widgets that exist and the entries that new widgets get.
  void install(const detail::theme_entry* next) {
    if (theme_ == nullptr) {
      theme_ = lv_theme_create();
      contract_assert(theme_ != nullptr);  // LVGL's heap is too small for a theme
      lv_theme_set_parent(theme_, lv_display_get_theme(raw_));
      lv_theme_set_apply_cb(theme_, &detail::apply_theme);
      lv_theme_set_user_data(theme_, const_cast<detail::theme_entry*>(next));
      lv_display_set_theme(raw_, theme_);
      // LVGL styles the bottom layer there, not the screen that is shown.
      lv_theme_apply(lv_display_get_screen_active(raw_));
    } else if (current_ != nullptr) {
      for (lv_obj_t* root : {lv_display_get_screen_active(raw_), lv_display_get_layer_bottom(raw_),
                             lv_display_get_layer_top(raw_), lv_display_get_layer_sys(raw_)})
        detail::restyle(root, current_, next);
      lv_theme_set_user_data(theme_, const_cast<detail::theme_entry*>(next));
    }
    current_ = next;
  }

  void switch_to(std::size_t index) {
    if (followed_[index] != current_) install(followed_[index]);
    if (index != mode_seen_) {
      for (lv_obj_t* root : {lv_display_get_screen_active(raw_), lv_display_get_layer_bottom(raw_),
                             lv_display_get_layer_top(raw_), lv_display_get_layer_sys(raw_)})
        detail::switch_mode_in(root, mode_seen_, index);
      mode_seen_ = index;
    }
    detail::mode_now = index;
  }

  template <class S>
  static std::size_t index_of(const void* state) {
    return detail::enumerator_index(static_cast<const S*>(state)->get());
  }

  struct follower : detail::watch_node {
    display* owner = nullptr;
    const void* source = nullptr;
    std::size_t (*index_of)(const void*) = nullptr;
  };

  static void follow_changed(detail::watch_node& node) {
    auto& self = static_cast<follower&>(node);
    self.owner->switch_to(self.index_of(self.source));
  }

  // LVGL has drawn `where`. In a frame `pixels` is the frame; in a band it is the piece.
  static void drawn(lv_display_t* raw, const lv_area_t* where, std::uint8_t* pixels) {
    auto& self = *static_cast<display*>(lv_display_get_driver_data(raw));
    if (self.room_.muted) {
      self.room_.spoiled = true;  // in a frame, LVGL drew over the pictures
      return lv_display_flush_ready(raw);
    }
    if (self.call_ != nullptr) self.call_(self, self.area_of(*where), self.piece(*where, pixels));
    lv_display_flush_ready(raw);
  }

  // The same for a display that keeps frames. It is LVGL's flush function only once keep_frames() has run, so a
  // program that keeps no frames holds none of the keeper's code.
  static void drawn_into_a_frame(lv_display_t* raw, const lv_area_t* where, std::uint8_t* pixels) {
    auto& self = *static_cast<display*>(lv_display_get_driver_data(raw));
    if (!self.room_.muted)
      self.keeper_.keep(self.area_of(*where), reinterpret_cast<const std::byte*>(pixels), self.line_of(*where));
    lv_display_flush_ready(raw);
  }

  area area_of(const lv_area_t& where) const {
    return {where.x1, where.y1, lv_area_get_width(&where), lv_area_get_height(&where)};
  }

  // The bytes from one line of a drawn piece to the next.
  std::size_t line_of(const lv_area_t& where) const {
    return lv_draw_buf_width_to_stride(static_cast<std::uint32_t>(lv_area_get_width(&where)),
                                       lv_display_get_color_format(raw_));
  }

  std::span<const std::byte> piece(const lv_area_t& where, const std::uint8_t* pixels) const {
    return {reinterpret_cast<const std::byte*>(pixels),
            line_of(where) * static_cast<std::size_t>(lv_area_get_height(&where))};
  }

  lv_display_t* raw_;
  lv_theme_t* theme_ = nullptr;
  const detail::theme_entry* current_ = nullptr;  // the entries that the widgets hold now
  std::size_t mode_seen_ = 0;                     // the mode that the mode looks of its widgets are in
  follower follower_;
  std::array<const detail::theme_entry*, detail::most_followed_themes> followed_{};
  void* object_ = nullptr;
  void (*function_)() = nullptr;
  void (*call_)(const display&, area, std::span<const std::byte>) = nullptr;
  void (*hide_)(void*) = nullptr;
  void (*show_)(void*) = nullptr;
  void (*detach_)(void*, display&) = nullptr;
  bool visible_ = true;
  bool shown_ = true;  // what the platform says
  bool out_ = false;   // the screen rests and is out
  detail::input_guard* guard_ = nullptr;
  detail::picture_room room_{};
  detail::frame_keeper keeper_{};
  detail::watch_list visible_watchers_;  // told when visible() changes; nothing is allocated
};

namespace detail {

// What CppReflectUI itself follows of a display, such as a task that pauses while it is hidden.
struct display_access {
  static watch_list& visible_watchers(display& d) noexcept { return d.visible_watchers_; }
  static picture_room& room(display& d) noexcept { return d.room_; }
  static input_guard* guard(const display& d) noexcept { return d.guard_; }
  static void set_guard(display& d, input_guard* guard) noexcept { d.guard_ = guard; }
  static void put_out(display& d, bool now) { d.put_out(now); }
};

// The CppReflectUI display that `raw` belongs to, or null for a display made through the C API.
inline display* display_of_raw(lv_display_t* raw) noexcept {
  return raw == nullptr ? nullptr : static_cast<display*>(lv_display_get_driver_data(raw));
}

}  // namespace detail

// The display a widget is on. The widget must be on a display made as a crui::display.
inline display& display_of(obj widget)
  pre(widget.raw() != nullptr)
  pre(detail::display_of_raw(lv_obj_get_display(widget.raw())) != nullptr)
{
  return *detail::display_of_raw(lv_obj_get_display(widget.raw()));
}

}  // namespace crui
