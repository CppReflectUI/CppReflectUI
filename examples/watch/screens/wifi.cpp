// The Wi-Fi networks: the ones in reach and the ones the watch knows, and the page of one of them.

#include "../wifi.hpp"

#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/list.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [networks]
// One network: its name over what it is, and how well it is heard. The joined one is filled.
constexpr auto network_row = crui::button(
  {
    .checked = crui::bind(&wifi_network::joined),
    .size    = {100 * pct, crui::size_content},
    .style   = crui::look<"network-row">,
  },
  crui::group(
    {
      .clickable = false,  // a tap on the words is one on the row
      .height    = crui::size_content,
      .style     = crui::look<"network-words">,
    },
    crui::label({
      .long_mode = "dots",
      .text      = crui::bind(&wifi_network::name),
      .width     = 100 * pct,
      .style     = crui::look<"network-name"> | message_body,
    }),
    crui::label({.text = crui::bind(&wifi_network::says), .style = label_text})
  ),
  crui::label({.text = crui::bind(&wifi_network::signal), .style = control_icons})
);

// The task ends with the row.
crui::task<> choose_on_tap(crui::obj row, wifi_id id) {
  for (;;) {
    co_await row.next().clicked;
    choose_network(id);
  }
}

void start_row(crui::obj row, const wifi_network& n) { crui::spawn(choose_on_tap(row, n.id), row); }

constexpr auto wifi = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap},
  crui::group(
    {.scroll_dir = "ver", .style = crui::look<"message-page">},
    crui::label({.text = crui::bind(wifi_note), .style = crui::look<"muted"> | label_text}),
    crui::each(networks, &wifi_network::id, {.on_row = &start_row}, network_row),
    crui::label({
      .long_mode = "wrap",
      .text      = "A 5 GHz network is not heard by this watch.",
      .width     = 100 * pct,
      .style     = crui::look<"muted"> | caption_text | crui::style({.text_align = "center"}),
    })
  ),
  now
);
//! [networks]

// FORGET asks once more before it acts.
constinit crui::state forget_text{"FORGET"};
constinit bool asked = false;

void forget() {
  if (std::exchange(asked, true)) return forget_chosen();
  forget_text = "SURE?";
}

constexpr auto network = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({
      .long_mode = "dots",
      .text      = crui::bind(chosen_name),
      .width     = 100 * pct,
      .style = crui::look<"network-name"> | message_body | crui::style({.text_align = "center"}),
    }),
    crui::label({.text = crui::bind(chosen_says), .style = title_text}),
    crui::label({.text = crui::bind(chosen_hint), .style = crui::look<"muted"> | caption_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">},
      crui::button(
        {
          .hidden     = crui::bind(cannot_join),
          .style      = crui::look<"square-fill">,
          .on_clicked = &join_chosen,
        },
        crui::label({
          .align = "center",
          .text  = crui::bind(chosen_join_text),
          .style = label_text,
        })
      ),
      crui::button(
        {.hidden = crui::bind(cannot_forget), .style = crui::look<"tile">, .on_clicked = &forget},
        crui::label({.text = crui::bind(forget_text), .style = label_text})
      )
    )
  )
);

void begin(crui::held<wifi>) { look_for_networks(); }

void begin_network(crui::held<network>) {
  forget_text = "FORGET";
  asked       = false;
}

}  // namespace

constinit const crui::page wifi_page         = crui::page_of<wifi, {.on_front = &begin}>;
constinit const crui::page wifi_network_page = crui::page_of<network, {.on_front = &begin_network}>;

}  // namespace watch
