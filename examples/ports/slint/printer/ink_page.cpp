// The Ink page: four tubes that fill to the level of each ink.

#include "fonts.hpp"
#include "pages.hpp"
#include "parts.hpp"

namespace printer {
namespace {

constexpr int tube_gap    = 50;
constexpr int tube_width  = (page_width * 3 / 4 - 3 * tube_gap) / 4;
constexpr int tube_height = (window_height - plain_header_height) * 65 / 100;
constexpr int tubes_left  = (page_width - (4 * tube_width + 3 * tube_gap)) / 2;
constexpr int tubes_top   = (window_height - plain_header_height - tube_height) / 2;
constexpr int pill_height = 30;

constexpr auto title_font = type(tok.text.title);
constexpr auto small_font = type(tok.text.small);

// One tube: its outline, the ink that rises in it, and the level written on a label.
template <class Ink>
constexpr auto tube(std::string_view fill_id, const Ink& ink, const char* percent) {
  return crui::group(
    {.size = {tube_width * px, tube_height * px}},
    crui::group(
      {
        .id    = fill_id,
        .align = "bottom_mid",
        .size  = {tube_width * px, 0 * px},
      },
      crui::group({
        .align = "bottom_mid",
        .size  = {tube_width * px, tube_height * px},
        .style = {
          .bg_color = ink,
          .bg_opa   = tok.solid,
          .radius   = tok.ink.radius,
        },
      })
    ),
    crui::group({
      .size = {100 * pct, 100 * pct},
      .style = {
        .border_color = tok.color.neutral,
        .border_width = tok.control.line,
        .radius       = tok.ink.radius,
      },
    }),
    crui::group(
      {
        .align = "bottom_mid",
        .size  = {tube_width / 2 * px, pill_height * px},
        .y     = -pill_height * px,
        .style = {
          .bg_color = tok.ink.pill,
          .bg_opa   = tok.ink.pill_opa,
          .radius   = tok.ink.radius,
        },
      },
      crui::label({
        .align = "center",
        .text  = percent,
        .style = {.text_color = tok.ink.text, .text_font = small_font},
      })
    )
  );
}

constexpr int levels[] = {90, 50, 80, 10};

constexpr auto ui = crui::group(
  {
    .size  = {100 * pct, 100 * pct},
    .style = {.bg_color = tok.window.background, .bg_opa = tok.solid},
  },
  plain_header("Ink Level", title_font),
  crui::group(
    {
      .flex_flow = "row",
      .size      = {100 * pct, (window_height - plain_header_height) * px},
      .y         = plain_header_height * px,
      .style = {
        .pad_gap  = crui::raw(tube_gap * px),
        .pad_left = crui::raw(tubes_left * px),
        .pad_top  = crui::raw(tubes_top * px),
      },
    },
    tube("yellow", tok.ink.yellow, "90%"), tube("cyan", tok.ink.cyan, "50%"),
    tube("magenta", tok.ink.magenta, "80%"), tube("black", tok.ink.black, "10%")
  )
);

//! [rise]
// The ink rises to its level, a moment after the page appears.
crui::task<> fill(crui::obj ink, int level) {
  co_await crui::animate(
    ink, {.height = {0 * px, tube_height * level / 100 * px}}, tok.motion.ink_time, tok.motion.ink
  );
}

crui::task<> rise(crui::obj a, crui::obj b, crui::obj c, crui::obj d) {
  co_await crui::sleep(tok.motion.ink_delay);
  crui::spawn(fill(a, levels[0]), a);
  crui::spawn(fill(b, levels[1]), b);
  crui::spawn(fill(c, levels[2]), c);
  crui::spawn(fill(d, levels[3]), d);
}
//! [rise]

// Each time the page is shown, its levels rise.
void start_ink(crui::held<ui> page) {
  crui::spawn(
    rise(
      crui::obj{page->get<"yellow">().raw()},
      crui::obj{page->get<"cyan">().raw()},
      crui::obj{page->get<"magenta">().raw()},
      crui::obj{page->get<"black">().raw()}
    ),
    page->root()
  );
}

}  // namespace

constinit const crui::page ink_page = crui::page_of<ui, {.on_shown = &start_ink}>;

}  // namespace printer
