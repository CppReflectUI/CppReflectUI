#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

constinit crui::state<bool> details_wanted{false};
constinit crui::computed note_hidden{[](bool wanted) { return !wanted; }, details_wanted};

constexpr auto ui = crui::group(
  crui::checkbox({
    .align   = "center",
    .checked = crui::bind(details_wanted),
    .text    = "Show extra details",
    .style   = original_sizes,
  }),
  crui::label({
    .align  = "center",
    .hidden = crui::bind(note_hidden),
    .text   = "Visible while the box is ticked.",
    .y      = 30 * px,
  })
);

}  // namespace

void widgets::checkbox_bind_checked(crui::obj screen) { crui::place<ui>(screen); }
