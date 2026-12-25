#include "widgets.hpp"

namespace {

using namespace crui::units;

// What the first label shows. Each button writes its own word into it.
// The C example keeps the text in a string subject with a 256 byte buffer. Here the
// state holds a pointer to a string literal, so nothing is copied.
constinit crui::state<const char*> status{"Hello"};

void show_idle() { status = "Idle"; }

void show_running() { status = "Running"; }

constexpr auto ui = crui::group(
  crui::label({
    .align = "center",
    .text  = crui::bind(status),
    .y     = -50 * px,
  }),
  crui::button(
    {.align = "center", .style = widgets::original_sizes, .on_clicked = &show_idle},
    crui::label({.align = "center", .text = "Idle"})
  ),
  crui::button(
    {
      .align      = "center",
      .y          = 50 * px,
      .style      = widgets::original_sizes,
      .on_clicked = &show_running,
    },
    crui::label({.align = "center", .text = "Running"})
  )
);

}  // namespace

void widgets::label_bind_text(crui::obj screen) { crui::place<ui>(screen); }
