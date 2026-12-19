// A year of days in a window: 365 rows, and the widgets of the six that the window shows.
// docs/lists.md walks through this file.
//
//   long_list    writes long_list.png

#include <crui/list.hpp>
#include <crui/crui.hpp>
#include <crui/png.hpp>

using namespace crui::units;

namespace {

constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr auto tok = crui::tokens<tokens_json>;

//! [model]
struct day {
  crui::counter number;
  const char* weekday;
};

constexpr int days = 365;
constinit crui::list<day, days> year;
constinit crui::state pan{0 * px};  // how far the list has moved
//! [model]

//! [window]
constexpr int row    = tok.size.row->raw();
constexpr int window = tok.size.window->raw();
// Five rows fit the window, and while the list moves its edges cut a sixth.
constexpr int kept = window / row + 1;

constexpr auto day_row = crui::group(
  {
    .size = {100 * pct, (row - tok.space.between->raw()) * px},
    .style = {
      .bg_color = tok.color.row,
      .bg_opa   = tok.opacity.opaque,
      .pad_all  = tok.space.edge,
      .radius   = tok.radius.row,
    },
  },
  crui::label({
    .align = "left_mid",
    .text  = crui::bind(&day::number, "Day {}"),
    .style = {.text_color = tok.color.text},
  }),
  crui::label({
    .align = "right_mid",
    .text  = crui::bind(&day::weekday),
    .style = {.text_color = tok.color.quiet},
  })
);

constexpr auto ui = crui::group(
  {
    .size = {tok.size.across, tok.size.window},
    .style =
      {.bg_color = tok.color.screen, .bg_opa = tok.opacity.opaque, .pad_hor = tok.space.edge},
  },
  crui::each_visible(year, {.at = crui::bind(pan), .row_size = row * px, .rows = kept}, day_row)
);
//! [window]

constinit crui::frame<320, 240> frame;

constexpr const char* const weekdays[] = {
  "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"
};
constexpr int week = 7;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  for (int i = 0; i < days; ++i) {
    if (!year.push_back({crui::counter{i + 1}, weekdays[i % week]})) return 2;
  }
  //! [move]
  // Day 200 a third of a row above the window's top: the widgets are the same six.
  constexpr int first = 199;
  pan                 = (first * row + row / 3) * px;
  //! [move]
  app.step();
  return crui::write_png(display.screen(), "long_list.png") ? 0 : 3;
}
