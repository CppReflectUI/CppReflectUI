// The short examples of the pages that no example program of the repository shows: the pages quote them from here,
// so that they are built. Nothing runs: a file that does not compile is the test.
#include <crui/all.hpp>

namespace docs_examples {

using namespace crui::units;

int clicks = 0;

//! [open]
crui::task<> open(crui::view<"arc"> arc) {
  co_await crui::animate(arc, {.value = {0, 100}}, 300 * ms);
  bool finished = co_await crui::animate(arc, {.width = {80 * px, 120 * px}}, 200 * ms);
  if (!finished) co_return;  // the arc was deleted
}
//! [open]

//! [appear]
crui::task<> appear(crui::view<"label"> label) {
  co_await crui::animate(label, {.opa = {0 * pct, 100 * pct}}, 220 * ms, crui::ease::out_quad);
  co_await crui::animate(label, {.translate_y = {0 * px, -24 * px}}, 220 * ms);
}
//! [appear]

//! [press]
crui::task<> press(crui::view<"arc"> arc) {
  co_await crui::animate(crui::in<"indicator">(arc), {.arc_width = {2 * px, 8 * px}}, 120 * ms);
  co_await crui::animate(crui::in<"knob", "pressed">(arc), {.opa = {20 * pct, 100 * pct}}, 120 * ms);
}
//! [press]

//! [count_clicks]
crui::task<> count_clicks(crui::view<"button"> button) {
  for (;;) {  // ends by itself when the button is deleted
    co_await button.next().clicked;
    co_await crui::sleep(100 * ms);
    ++clicks;
  }
}
//! [count_clicks]

//! [confirm]
crui::task<bool> confirm(crui::view<"button"> ok, crui::view<"button"> cancel) {
  co_return co_await crui::first(
    ok.next().clicked.then([] { return true; }),
    cancel.next().clicked.then([] { return false; }),
    crui::sleep(5 * sec).then([] { return false; })
  );
}
//! [confirm]

//! [chip]
template <class Design = crui::override>
constexpr auto chip = crui::box({.style = crui::look<"chip", Design>});
//! [chip]

}  // namespace docs_examples

int main() { return 0; }
