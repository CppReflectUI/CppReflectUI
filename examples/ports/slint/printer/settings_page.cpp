// The Settings page: two groups of options, with check boxes and choices.

#include <crui/image.hpp>

#include "fonts.hpp"
#include "pages.hpp"
#include "parts.hpp"

namespace printer {
namespace {

constinit crui::state<bool> turbo{true};
constinit crui::state<bool> eco{false};
constinit crui::state<bool> sort_pages{true};

void toggle_turbo() { turbo = !turbo.get(); }
void toggle_eco() { eco = !eco.get(); }
void toggle_sort() { sort_pages = !sort_pages.get(); }

constexpr int box_size         = 32;
constexpr int label_x          = margin;
constexpr int control_x        = 170;
constexpr int control_width    = 170;
constexpr int second_label_x   = 350;
constexpr int second_control_x = 530;
constexpr int second_width     = page_width - margin - second_control_x;
constexpr int heading_step     = 22 + gap;
constexpr int row_general      = plain_header_height + margin + heading_step;
constexpr int row_defaults     = row_general + box_size + gap;
constexpr int row_layout       = row_defaults + heading_step;
constexpr int row_quality      = row_layout + 52 + gap;
constexpr int row_color        = row_quality + 52 + gap;

constexpr auto title_font = type(tok.text.title);
constexpr auto label_font = type(tok.text.label);
constexpr auto body_font  = type(tok.text.body);

constexpr auto box_look = crui::style({
  .bg_color     = tok.control.background,
  .bg_opa       = tok.solid,
  .border_color = tok.control.border,
  .border_width = tok.control.line,
  .radius       = tok.queue.dot,
});

// A check box: a square that is checked while its state is on, with a tick, and its name.
// The tick follows the state itself: a state that is set before the children exist does not trickle.
template <class On>
constexpr auto check_box(const char* name, const On& on, void (*toggle)(), int x, int y) {
  return crui::group(
    {
      .size = {control_width * px, box_size * px},
      .x    = x * px,
      .y    = y * px,
    },
    crui::group(
      {
        .checked    = crui::bind(on),
        .size       = {box_size * px, box_size * px},
        .style      = box_look | original_sizes,
        .on_clicked = toggle,
      },
      crui::image({
        .align   = "center",
        .checked = crui::bind(on),
        .src     = crui::image_file<icons::check>,
        .style = {
          .image_opa         = tok.clear,
          .image_recolor     = tok.ink.accent,
          .image_recolor_opa = tok.tint,
        },
        .style_checked = {.image_opa = tok.solid},
      })
    ),
    crui::label({
      .align = "left_mid",
      .text  = name,
      .x     = (box_size + gap) * px,
      .style = {.text_color = tok.label.primary, .text_font = body_font},
    })
  );
}

constexpr auto heading(const char* text, int y) {
  return crui::label({
    .text = text,
    .x    = margin * px,
    .y    = y * px,
    .style =
      original_colors | crui::style({.text_color = tok.color.muted, .text_font = label_font}),
  });
}

constexpr auto name(const char* text, int x, int y) {
  return crui::label({
    .text  = text,
    .x     = x * px,
    .y     = (y + 14) * px,
    .style = {.text_color = tok.label.primary, .text_font = label_font},
  });
}

constexpr auto drop(const char* options, int x, int y, int width) {
  return crui::dropdown({
    .options = options,
    .size    = {width * px, 52 * px},
    .symbol  = crui::image_file<icons::down>,
    .x       = x * px,
    .y       = y * px,
    .style   = dropdown_look(body_font),
  });
}

constexpr auto ui = crui::group(
  {
    .size  = {100 * pct, 100 * pct},
    .style = {.bg_color = tok.window.background, .bg_opa = tok.solid},
  },
  plain_header("Settings", title_font), heading("General", plain_header_height + margin),
  name("TURBO mode", label_x, row_general - 14),
  check_box("", turbo, &toggle_turbo, control_x, row_general),
  name("Power Management", second_label_x, row_general - 14),
  check_box("Eco Mode", eco, &toggle_eco, second_control_x, row_general),
  heading("Defaults", row_defaults), name("Layout", label_x, row_layout),
  drop("Portrait\nLandscape", control_x, row_layout, control_width),
  name("Paper Tray", second_label_x, row_layout),
  drop("Special Tray\nTray 1\nTray 2", second_control_x, row_layout, second_width),
  name("Quality", label_x, row_quality),
  drop("Best\nMedium\nDraft", control_x, row_quality, control_width),
  name("Language", second_label_x, row_quality),
  drop("English\nFrench", second_control_x, row_quality, second_width),
  name("Color Mode", label_x, row_color),
  drop("Grayscale\nColor", control_x, row_color, control_width),
  name("Paper Handling", second_label_x, row_color),
  check_box("Sort Pages", sort_pages, &toggle_sort, second_control_x, row_color + 10)
);

}  // namespace

constinit const crui::page settings_page = crui::page_of<ui>;

}  // namespace printer
