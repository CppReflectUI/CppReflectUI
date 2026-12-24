#pragma once

// The small components the screens are built from. Each is a function that returns a piece of
// tree. A page's file instantiates the ones it uses. Fonts come in as arguments: a font costs
// compile time, and each page makes the sizes it shows.

#include <crui/image.hpp>

#include "images.hpp"
#include "state.hpp"
#include "ui.hpp"

namespace treadmill {

// An empty box at a place, holding the children.
template <class... Child>
constexpr auto at(const box& b, const Child&... children) {
  if constexpr (sizeof...(Child) == 0)
    return crui::group({
      .size = {b.w * px, b.h * px},
      .x    = b.x * px,
      .y    = b.y * px,
    });
  else
    return crui::group(
      {
        .size = {b.w * px, b.h * px},
        .x    = b.x * px,
        .y    = b.y * px,
      },
      children...
    );
}

// A box with a color.
constexpr auto filled(const box& b, const auto& color) {
  return crui::group({
    .size  = {b.w * px, b.h * px},
    .x     = b.x * px,
    .y     = b.y * px,
    .style = {.bg_color = color, .bg_opa = tok.solid},
  });
}

// A picture at a place.
template <const auto& Picture>
constexpr auto picture(int x, int y) {
  return crui::image({
    .src = crui::image_file<Picture>,
    .x   = x * px,
    .y   = y * px,
  });
}

// The arrows, the switch and the names of the looks are lower than what a finger hits with ease. The port keeps
// their sizes.
constexpr auto original_sizes = crui::touch_unchecked<"the sizes are the original's">;

// Text lies beside and on pictures here, and some of it is fainter than crui asks for. The port keeps
// the pictures and the colors.
constexpr auto text_look(const auto& color, const auto& font) {
  return crui::style({.text_color = color, .text_font = font}) |
         crui::contrast_unchecked<"the pictures and the colors are the original's">;
}

// Text in the middle of a box, on the left of it, or at its top. The text is a string, or a binding.
constexpr auto text_middle(const box& b, const auto& text, const auto& font, const auto& color) {
  return at(
    b,
    crui::label({
      .align = "center",
      .text  = text,
      .style = text_look(color, font),
    })
  );
}

constexpr auto text_left(const box& b, const auto& text, const auto& font, const auto& color) {
  return at(
    b,
    crui::label({
      .align = "left_mid",
      .text  = text,
      .style = text_look(color, font),
    })
  );
}

constexpr auto text_top(const box& b, const auto& text, const auto& font, const auto& color) {
  return at(
    b,
    crui::label({
      .align = "top_mid",
      .text  = text,
      .style = text_look(color, font),
    })
  );
}

// A button with a small arrow on it. A rim of the outer color, and a face that the finger changes.
template <bool Flipped>
constexpr auto arrow_button(const box& b, void (*clicked)()) {
  const auto style = crui::style({
    .bg_color     = tok.arrow.face,
    .bg_opa       = tok.solid,
    .border_color = tok.arrow.rim,
    .border_width = tok.arrow.rim_width,
    .pad_all      = tok.space.none,
    .radius       = tok.arrow.radius,
    .shadow_width = crui::raw(0 * px),
  });
  const auto pressed =
    crui::style({.bg_color = tok.arrow.face_down, .border_color = tok.arrow.rim_down});
  if constexpr (Flipped)
    return crui::button(
      {
        .size          = {b.w * px, b.h * px},
        .x             = b.x * px,
        .y             = b.y * px,
        .style         = style | original_sizes,
        .style_pressed = pressed,
        .on_clicked    = clicked,
      },
      crui::image({
        .align    = "center",
        .rotation = 180 * deg,
        .src      = crui::image_file<pictures::arrow>,
      })
    );
  else
    return crui::button(
      {
        .size          = {b.w * px, b.h * px},
        .x             = b.x * px,
        .y             = b.y * px,
        .style         = style | original_sizes,
        .style_pressed = pressed,
        .on_clicked    = clicked,
      },
      crui::image({.align = "center", .src = crui::image_file<pictures::arrow>})
    );
}

// START, PAUSE and STOP: a rim of the button's color, and a black face that the finger takes away.
template <const auto& Icon>
constexpr auto big_button(
  const box& b, const auto& rim, const auto& face, const char* name, const auto& font,
  void (*clicked)()
) {
  return crui::button(
    {
      .size = {b.w * px, b.h * px},
      .x    = b.x * px,
      .y    = b.y * px,
      .style = {
        .bg_color     = face,
        .bg_opa       = tok.solid,
        .border_color = rim,
        .border_width = tok.button.rim_width,
        .pad_all      = tok.space.none,
        .radius       = tok.button.radius,
        .shadow_width = crui::raw(0 * px),
      },
      .style_pressed = {.bg_color = rim},
      .on_clicked    = clicked,
    },
    crui::image({
      .align = "left_mid",
      .src   = crui::image_file<Icon>,
      .x     = button_icon_x * px,
    }),
    crui::label({
      .align = "left_mid",
      .text  = name,
      .x     = button_text_x * px,
      .style = text_look(tok.label.on_button, font),
    })
  );
}

// The switch between manual and auto: a black track and a handle that sits over the chosen word.
constexpr auto mode_toggle(const box& b, const auto& track, const auto& handle) {
  const auto track_look = crui::style({
    .bg_color     = track,
    .bg_opa       = tok.solid,
    .pad_all      = tok.space.none,
    .radius       = tok.toggle.radius,
    .shadow_width = crui::raw(0 * px),
  });
  const auto handle_at  = [&](int x, const auto& hidden) {
    return crui::group({
       .hidden = hidden,
       .size   = {switch_handle.w * px, switch_handle.h * px},
       .x      = x * px,
       .y      = switch_handle.y * px,
       .style = {
         .bg_color = handle,
         .bg_opa   = tok.solid,
         .radius   = tok.toggle.radius,
       },
    });
  };
  return crui::button(
    {
      .size       = {b.w * px, b.h * px},
      .x          = b.x * px,
      .y          = b.y * px,
      .style      = track_look | original_sizes,
      .on_clicked = &toggle_mode,
    },
    handle_at(switch_manual_x, crui::bind(auto_mode)),
    handle_at(switch_auto_x, crui::bind(manual_mode)),
    picture<pictures::manual_mode>(switch_manual_icon_x, switch_icon_y),
    picture<pictures::auto_mode>(switch_auto_icon_x, switch_icon_y)
  );
}

// One of the three looks. The one that is on has its name dark and a bar under it.
template <look L, bool On>
constexpr auto look_button(
  int column, const char* name, const auto& font, const auto& on, const auto& off
) {
  const auto style = crui::style({
    .bg_opa       = tok.clear,
    .pad_all      = tok.space.none,
    .shadow_width = crui::raw(0 * px),
  });
  if constexpr (On)
    return crui::button(
      {
        .size       = {theme_button_width * px, theme_button_height * px},
        .x          = column * theme_button_step * px,
        .style      = style | original_sizes,
        .on_clicked = &choose_look<L>,
      },
      text_top(theme_title, name, font, on),
      filled(theme_marker, on)
    );
  else
    return crui::button(
      {
        .size       = {theme_button_width * px, theme_button_height * px},
        .x          = column * theme_button_step * px,
        .style      = style | original_sizes,
        .on_clicked = &choose_look<L>,
      },
      text_top(theme_title, name, font, off)
    );
}

// A reading in a ring: a picture, what it is, and the number.
template <const auto& Icon>
constexpr auto info_panel(
  const box& b, const char* title, const auto& count, const auto& caption_font,
  const auto& count_font, const auto& color
) {
  return at(
    b,
    picture<Icon>(info_icon.x, info_icon.y),
    text_middle(info_title, title, caption_font, color),
    text_middle(info_count, count, count_font, color)
  );
}

// A setting with an arrow on each side: its picture, its value, its name and its unit.
template <const auto& Icon>
constexpr auto settings_panel(
  const box& b, const char* title, const char* unit, const auto& value, void (*less)(),
  void (*more)(), const auto& value_font, const auto& title_font, const auto& unit_font,
  const auto& color
) {
  return at(
    b,
    picture<Icon>(settings_icon.x, settings_icon.y),
    text_middle(settings_value, value, value_font, color),
    text_left(settings_title, title, title_font, color),
    text_left(settings_unit, unit, unit_font, color),
    arrow_button<false>(arrow_left, less),
    arrow_button<true>(arrow_right, more)
  );
}

// The ring behind a reading: a pale disc with a red rim.
constexpr auto ring(const box& b) {
  return crui::group({
    .size  = {b.w * px, b.h * px},
    .x     = b.x * px,
    .y     = b.y * px,
    .style = {
      .bg_color     = tok.ring.fill,
      .bg_opa       = tok.ring.fill_strength,
      .border_color = tok.ring.color,
      .border_width = tok.ring.width,
      .radius       = tok.ring.radius,
    },
  });
}

// The track with the time and the pace in it, and the dot that goes round it.
template <const auto& Colors>
constexpr auto track_view_of(
  const auto& label_font, const auto& unit_font, const auto& pace_font, const auto& clock_font
) {
  return at(
    track_view,
    picture<pictures::track>(track_picture.x, track_picture.y),
    at(
      pace_display,
      text_middle(pace_value, crui::bind(pace_text), pace_font, Colors.primary),
      text_middle(pace_unit, "(MINS/Mi)", unit_font, Colors.primary),
      text_middle(pace_title, "PACE", label_font, Colors.primary)
    ),
    at(
      time_display,
      text_top(time_value, crui::bind(time_text), clock_font, Colors.primary),
      text_middle(time_title, "Time", label_font, Colors.primary),
      picture<pictures::clock>(time_icon.x, time_icon.y)
    )
  );
}

// The dot that goes round the track. It is a child of the screen, not of the track's box, which would
// cut off the half of it that passes the box's edge.
constexpr auto runner_dot() {
  return crui::image({
    .id  = "runner",
    .src = crui::image_file<pictures::runner>,
    .x   = (track_view.x + runner_start_x) * px,
    .y   = (track_view.y + runner_start_y) * px,
  });
}

}  // namespace treadmill
