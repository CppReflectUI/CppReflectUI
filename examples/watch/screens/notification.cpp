// A message: its kind, who or what it is from, what it says, and two answers. Either answer, or a
// swipe down, puts it away. Writing a reply is not designed yet, so REPLY only puts it away too.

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
void put_away() { current = screen::applications; }

constexpr auto message = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"column">},
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"chip">},
    crui::icon<"calendar">({.style = mark_icons}),
    crui::label({.text = "CALENDAR", .style = label_text})
  ),
  crui::label({.text = "REVIEW", .style = title_text}),
  crui::label({.text = "Starts in 15 minutes, room 2.", .style = caption_text})
);

constexpr auto answers = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"buttons">},
  crui::button(
    {.style = crui::look<"square">, .on_clicked = &put_away},
    crui::label({.text = "DISMISS", .style = label_text})
  ),
  crui::button(
    {.style = crui::look<"square-fill">, .on_clicked = &put_away},
    crui::label({.text = "REPLY", .style = label_text})
  )
);
//! [message]

constexpr auto notification = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down}, now,
  crui::group({.style = crui::look<"safe">}, message, answers)
);

}  // namespace

constinit const crui::page notification_page = crui::page_of<notification>;

}  // namespace watch
