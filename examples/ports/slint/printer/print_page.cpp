// The Print page: the whole queue, a wide card for each job with its details, Pause and Delete.

#include <crui/list.hpp>

#include "fonts.hpp"
#include "pages.hpp"
#include "parts.hpp"
#include "queue.hpp"

namespace printer {
namespace {

constexpr int card_width  = page_width - 2 * margin;
constexpr int card_height = 136;
constexpr int left_width  = 330;
constexpr int bar_width   = 164;

constexpr auto title_font    = type(tok.text.title);
constexpr auto body_font     = type(tok.text.body);
constexpr auto subtitle_font = type(tok.text.subtitle);
constexpr auto status_font   = type(tok.text.status);
constexpr auto detail_font   = type(tok.text.detail);

constexpr auto detail_row(const char* name, auto value, int y) {
  return crui::group(
    {
      .size = {240 * px, 20 * px},
      .x    = 0 * px,
      .y    = y * px,
    },
    crui::label({
      .text  = name,
      .style = {.text_color = tok.label.detail, .text_font = detail_font},
    }),
    crui::label({
      .align = "right_mid",
      .text  = value,
      .style =
        original_colors | crui::style({.text_color = tok.label.value, .text_font = detail_font}),
    })
  );
}

constexpr auto rule(int y) {
  return crui::group({
    .size  = {240 * px, 1 * px},
    .y     = y * px,
    .style = {.bg_color = tok.queue.rule, .bg_opa = tok.solid},
  });
}

// Pause does nothing in the original either.
void nothing() {}

// A tap on the Delete button of a card removes that card's job. The task ends with the card.
crui::task<> delete_on_tap(crui::obj button, job_id id) {
  co_await button.next().clicked;
  cancel_job(id);
}

//! [card]
constexpr auto status_text = crui::label({
  .text  = crui::bind(&job::status),
  .x     = 14 * px,
  .y     = 14 * px,
  .style = {.text_color = tok.label.secondary, .text_font = status_font},
});

// The ink grows with the share of the job that is done: LVGL rounds a grown item to the nearest
// pixel, where the original cuts it down, so the span is one pixel short to stay within a pixel.
constexpr auto ink = crui::group(
  {.flex_flow = "row", .size = {(bar_width - 1) * px, 100 * pct}},
  crui::group({
    .flex_grow = crui::bind(&job::progress),
    .size      = {0 * px, 100 * pct},
    .style = {
      .bg_color  = tok.color.foreground,
      .bg_opa    = tok.solid,
      .min_width = tok.queue.track,
      .radius    = tok.queue.dot,
    },
  }),
  crui::group({.flex_grow = crui::bind(&job::left), .size = {0 * px, 100 * pct}})
);

constexpr auto progress_bar = crui::group(
  {
    .size = {bar_width * px, tok.queue.track},
    .x    = (left_width - bar_width) * px,
    .y    = 18 * px,
    .style = {
      .bg_color = tok.color.neutral,
      .bg_opa   = tok.solid,
      .radius   = tok.queue.dot,
    },
  },
  ink
);

constexpr auto title_text = crui::label({
  .size  = {left_width * px, crui::size_content},
  .text  = crui::bind(&job::title),
  .x     = 14 * px,
  .y     = 38 * px,
  .style = {.text_color = tok.label.primary, .text_font = subtitle_font},
});

constexpr auto pause_button = crui::group(
  {.size = {110 * px, control_height * px}, .x = 14 * px, .y = 82 * px},
  icon_text_button<icons::pause>("pause", "Pause", &nothing, tok.button.primary, body_font)
);

constexpr auto delete_button = crui::group(
  {.size = {110 * px, control_height * px}, .x = (14 + 110 + 14) * px, .y = 82 * px},
  icon_text_button<icons::bin>("delete", "Delete", &nothing, tok.button.destructive, body_font)
);

constexpr auto details = crui::group(
  {
    .size = {240 * px, 100 * px},
    .x    = (card_width - 240 - 14) * px,
    .y    = 14 * px,
  },
  detail_row("Job Owner", crui::bind(&job::owner), 0), rule(24),
  detail_row("Pages", crui::bind(&job::pages, "{}"), 28), rule(52),
  detail_row("Size", crui::bind(&job::size), 56), rule(80),
  detail_row("Submitted", crui::bind(&job::submitted), 84)
);

constexpr auto card = crui::group(
  {
    .size = {card_width * px, card_height * px},
    .style = {
      .bg_color     = tok.window.background,
      .bg_opa       = tok.solid,
      .border_color = tok.color.neutral,
      .border_width = tok.control.line,
      .radius       = tok.queue.wide_radius,
    },
  },
  status_text, progress_bar, title_text, pause_button, delete_button, details
);
//! [on_row]
void start_card(crui::obj row, const job& j) {
  crui::spawn(delete_on_tap(crui::obj{crui::row_view<card>{row}.get<"delete">().raw()}, j.id), row);
}
//! [on_row]

constexpr auto ui = crui::group(
  {
    .size  = {100 * pct, 100 * pct},
    .style = {.bg_color = tok.window.background, .bg_opa = tok.solid},
  },
  back_header("Print", "Printing-Queue", title_font, body_font),
  crui::group(
    {
      .flex_flow = "column",
      .size      = {100 * pct, (window_height - header_height) * px},
      .y         = header_height * px,
      .style     = {.pad_all = tok.space.edge, .pad_gap = tok.space.card},
    },
    crui::each(queue, &job::id, {.on_row = &start_card}, card)
  )
);
//! [card]

}  // namespace

constinit const crui::page print_page = crui::page_of<ui>;

}  // namespace printer
