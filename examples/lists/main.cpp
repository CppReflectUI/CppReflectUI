// A playlist: rows that a program adds, moves and changes, and the selected row.
// docs/lists.md walks through this file.
//
//   lists    writes lists.png

//! [includes]
#include <crui/list.hpp>
#include <crui/crui.hpp>
//! [includes]
#include <crui/png.hpp>

using namespace crui::units;

namespace {

constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

//! [model]
struct track_id {
  int value;
};

struct track {
  track_id id;  // names the row
  const char* title;
  crui::counter plays;
};

constinit crui::list<track, 8> tracks;       // room for eight rows
constinit crui::state current{track_id{0}};  // the selected row; no track has the id 0
//! [model]

//! [row]
// One row: a button that is checked while it is the selected one. state_trickle hands that
// state to the labels, which style themselves for it.
constexpr auto track_row = crui::button(
  {
    .flex_align    = {"start", "center", "center"},
    .flex_flow     = "row",
    .state_trickle = true,
    .width         = 100 * pct,
    .style = {
      .bg_color = tok.color.row,
      .height   = tok.size.target,
      .pad_all  = tok.space.edge,
      .radius   = tok.radius.row,
    },
    .style_checked = {.bg_color = tok.color.selected},
  },
  crui::label({
    .flex_grow     = 1,
    .text          = crui::bind(&track::title),
    .style         = {.text_color = tok.color.text},
    .style_checked = {.text_color = tok.color.on_selected},
  }),
  crui::label({
    .text          = crui::bind(&track::plays, "{} plays"),
    .style         = {.text_color = tok.color.quiet},
    .style_checked = {.text_color = tok.color.on_selected},
  })
);
//! [row]

//! [tree]
constinit crui::computed has_tracks{
  [](crui::counter n) { return n.value > 0; },
  tracks.count(),
};

// Shown while the list is empty.
constexpr auto empty_note = crui::label({
  .hidden = crui::bind(has_tracks),
  .text   = "No tracks",
  .style  = {.text_color = tok.color.quiet},
});

// One row per track; the selected one is checked.
constexpr auto track_list = crui::group(
  {
    .flex_flow = "column",
    .size      = {100 * pct, crui::size_content},
    .style     = {.pad_gap = tok.space.gap},
  },
  crui::each(tracks, &track::id, {.selected = crui::bind(current)}, track_row)
);

// Groups: boxes without the theme's look, laid out as columns.
constexpr auto ui = crui::group(
  {
    .flex_flow = "column",
    .size      = {320 * px, 240 * px},
    .style = {
      .bg_color = tok.color.screen,
      .bg_opa   = tok.opacity.opaque,
      .pad_all  = tok.space.edge,
      .pad_gap  = tok.space.gap,
    },
  },
  empty_note, track_list
);
//! [tree]

constinit crui::frame<320, 240> frame;

//! [rows]
// The playlist to start with, in one constant.
constexpr track playlist[] = {
  {{4}, "Overture", crui::counter{0}},
  {{1}, "Intro", crui::counter{3}},
  {{2}, "Northern Lights", crui::counter{1}},
  {{3}, "Harbour", crui::counter{12}}
};
//! [rows]

//! [changes]
void play(std::size_t row) {
  tracks.update(row, [](track& t) { ++t.plays; });  // that row's labels are set again
}
//! [changes]

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  //! [fill]
  if (!tracks.assign(playlist)) return 2;  // builds a row for each track: full, or no memory
  //! [fill]
  //! [move]
  play(2);
  tracks.move(3, 1);      // Harbour moves up, with its widgets
  current = track_id{2};  // selects Northern Lights
  //! [move]
  app.step();
  return crui::write_png(display.screen(), "lists.png") ? 0 : 3;
}
