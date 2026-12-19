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
// does it, and the button then says so and takes no more taps until the page is opened again.
// The platform takes the wish and forgets the phone's keys.
enum class forget_step { offered, asked, done };
constinit crui::state step{forget_step::offered};
constinit bool forgetting = false;

const char* text_of(forget_step now) {
  if (now == forget_step::asked) return "TAP AGAIN";
  return now == forget_step::done ? "PHONE FORGOTTEN" : "FORGET PHONE";
}
constinit crui::computed forget_text{&text_of, step};

void forget() {
  if (step.get() == forget_step::done) return;
  forgetting = step.get() == forget_step::asked;
  step       = forgetting ? forget_step::done : forget_step::asked;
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
void begin(crui::held<about>) { step = forget_step::offered; }

}  // namespace

constinit const crui::page about_page = crui::page_of<about, {.on_shown = &begin}>;

bool take_a_forgetting() { return std::exchange(forgetting, false); }

}  // namespace watch
