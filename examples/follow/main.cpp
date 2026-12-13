// A position, a size and a value of a style that follow a state: a dot that a slider moves
// along a track, and that fades as it goes. docs/state.md shows this file.
//
//   follow    checks where the dot stands and writes follow.png

#include <crui/crui.hpp>
#include <crui/png.hpp>
#include <crui/signal.hpp>

namespace {

using namespace crui::units;

constexpr const auto& sig = crui::signal::dark_tokens;

constinit crui::frame<320, 160> frame;

// Longer than LVGL takes to move a slider to a new value.
constexpr auto slide = 500 * crui::ms;

//! [follow]
// How far along the track the dot is, in percent: the slider writes it.
constinit crui::state along{crui::percent{25}};

constexpr int track = 240;  // px, the way the dot can go
constexpr int dot   = 24;   // px across

// Where the dot stands, and how well it is seen: the further, the fainter.
constinit crui::computed dot_x{
  [](crui::percent p) { return p.value * (track - dot) / 100 * px; }, along
};
constinit crui::computed dot_seen{
  [](crui::percent p) { return crui::percent{100 - p.value / 2}; }, along
};

constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 160 * px}},
  crui::group(
    {.size = {track * px, dot * px}},
    crui::group({
      .id    = "dot",
      .size  = {dot * px, dot * px},
      .x     = crui::bind(dot_x),  // a position follows a state of a length
      .style = crui::style({
        .bg_color = sig.color.active,
        .bg_opa   = crui::raw(crui::opa::cover),
        .opa      = crui::bind(dot_seen),  // a value of the widget's own style follows a state too
        .radius   = sig.space._3,
      }),
    })
  ),
  crui::slider({
    .range = {0, 100},
    .value = crui::bind(along),
    .width = track * px,
  })
);
//! [follow]

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame, crui::signal::dark};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  app.step();
  if (root->get<"dot">().get<"x">() != along.get().value * (track - dot) / 100) return 2;
  //! [change]
  along = crui::percent{100};  // the dot goes to the end of the track, and is half as well seen
  //! [change]
  // The slider goes to its new value in LVGL's own time; the dot is there at once.
  app.advance(slide);
  app.step();
  // The picture draws the screen, and with it LVGL lays the widgets out again.
  if (!crui::write_png(display.screen(), "follow.png")) return 4;
  return root->get<"dot">().get<"x">() == track - dot ? 0 : 3;
}
