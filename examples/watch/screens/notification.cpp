// A message: its kind, its title, what it says, and two answers. DISMISS clears it on the phone too,
// CLOSE and a swipe down only here. Either goes back to the screen it was opened from.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [message]
void dismiss() {
  dismissed.update([](crui::counter n) { return crui::counter{n.value + 1}; });
  put_message_away();
}

void swiped_away(crui::swipe way) {
  if (way == crui::swipe::down) put_message_away();
}

constexpr auto message = crui::group(
  {.size = {100 * pct, crui::size_content}, .style = crui::look<"column">},
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"chip">},
    crui::icon<"bell">({.style = mark_icons}),
    crui::label({.text = crui::bind(message_kind), .style = label_text})
  ),
  crui::label(
    {.text  = crui::bind(message_title),
     .width = 100 * pct,
     .style = crui::look<"muted"> | title_text | crui::style({.text_align = "center"})}
  ),
  crui::label(
    {.text  = crui::bind(message_text),
     .width = 100 * pct,
     .style = message_body | crui::style({.text_align = "center"})}
  )
);

constexpr auto answers = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"buttons">},
  crui::button(
    {.style = crui::look<"square">, .on_clicked = &dismiss},
    crui::label({.text = "DISMISS", .style = label_text})
  ),
  crui::button(
    {.style = crui::look<"square-fill">, .on_clicked = &put_message_away},
    crui::label({.text = "CLOSE", .style = label_text})
  )
);
//! [message]

constexpr auto notification = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_away},
  crui::group({.scroll_dir = "ver", .style = crui::look<"message-page">}, message, answers),
  crui::group({.scroll_dir = "none", .style = crui::look<"edge">, .on_swiped = &swiped_away}), now
);

}  // namespace

constinit const crui::page notification_page = crui::page_of<notification>;

}  // namespace watch
