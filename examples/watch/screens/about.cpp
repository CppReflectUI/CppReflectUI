// About the watch: what it is, the day, how many messages of the phone it holds, and the one
// place where the wearer makes the watch forget its phone.
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../messages.hpp"
#include "../state.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [about]
// The wearer gives up the paired phone here, and nowhere else: the first tap asks, the second
// does it. The platform takes the wish and forgets the phone's keys.
constinit crui::state asked{false};
constinit bool forgetting = false;
constinit crui::computed forget_text{
  [](bool sure) { return sure ? "TAP AGAIN" : "FORGET PHONE"; }, asked
};

void forget() {
  if (asked.get()) forgetting = true;
  asked = !asked.get();
}

constexpr auto about = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "ABOUT", .style = crui::look<"muted"> | label_text}),
    crui::label({.text = "REFLECTWATCH", .style = title_text}),
    crui::label({.text = crui::bind(date), .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(messages.count(), "MESSAGES {}"), .style = label_text}),
    crui::button(
      {.style = crui::look<"tile-wide">, .on_clicked = &forget},
      crui::label({.text = crui::bind(forget_text), .style = label_text})
    )
  )
);
//! [about]

// The question is asked anew each time the page is opened.
void begin(crui::held<about>) { asked = false; }

}  // namespace

constinit const crui::page about_page = crui::page_of<about, {.on_shown = &begin}>;

bool take_a_forgetting() { return std::exchange(forgetting, false); }

}  // namespace watch
