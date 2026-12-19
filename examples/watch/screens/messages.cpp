// The messages the phone still has, newest first. A tap on one opens it; a swipe down leaves.

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../messages.hpp"
#include "../state.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/list.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [list]
constinit crui::computed has_messages{
  [](crui::counter n) { return n.value > 0; }, messages.count()
};

// One message: which app sent it, and its title on one line.
constexpr auto message_row = crui::button(
  {.size = {100 * pct, crui::size_content}, .style = crui::look<"message-row">},
  crui::label({.text = crui::bind(&message::kind), .style = crui::look<"advice"> | label_text}),
  crui::label({
    .long_mode = "dots",
    .text      = crui::bind(&message::title),
    .width     = 100 * pct,
    .style     = title_text,
  })
);

// A tap on a row opens its message, each time. The task ends with the row.
crui::task<> open_on_tap(crui::obj row, message_id id) {
  for (;;) {
    co_await row.next().clicked;
    open_message(id);
  }
}

void start_row(crui::obj row, const message& m) { crui::spawn(open_on_tap(row, m.id), row); }

constexpr auto list = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down},
  crui::group(
    {.scroll_dir = "ver", .style = crui::look<"message-page">},
    crui::label({.text = "MESSAGES", .style = crui::look<"muted"> | label_text}),
    crui::label({
      .hidden = crui::bind(has_messages),
      .text   = "Nothing waits on the phone.",
      .style  = message_body,
    }),
    crui::each(messages, &message::id, {.on_row = &start_row}, message_row)
  ),
  crui::group({.scroll_dir = "none", .style = crui::look<"edge">, .on_swiped = &swiped_down}), now
);
//! [list]

}  // namespace

constinit const crui::page messages_page = crui::page_of<list>;

}  // namespace watch
