#include "widgets.hpp"

namespace {

using namespace widgets;

// What the label says for each city, by the city's number. The label follows `status`,
// and the dropdown's event handler writes it. The C example writes the label's text in
// its handler instead.
constexpr const char* said[] = {
  "Selected: Berlin", "Selected: Paris", "Selected: Tokyo", "Selected: Sydney"
};
constinit crui::state<const char*> status{said[0]};

void show_choice(crui::event e) {
  status = said[e.target<crui::view<"dropdown">>().get<"selected">()];
}

constexpr auto ui = crui::group(
  {
    .flex_flow = "column",
    .style     = {.flex_cross_place = "center", .pad_row = tok.gap.md},
  },
  //! [list]
  crui::dropdown(
    {.options          = {"Berlin", "Paris", "Tokyo", "Sydney"},
     .style            = original_sizes,
     .on_value_changed = &show_choice}
  ),
  //! [list]
  crui::label({.text = crui::bind(status)})
);

}  // namespace

void widgets::dropdown_event(crui::obj screen) {
  status = said[0];  // as the C example: every time it is built it starts at the first
  crui::place<ui>(screen);
}
