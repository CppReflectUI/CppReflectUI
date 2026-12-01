// The short examples of the pages that no example program of the repository shows: the pages quote them from here,
// so that they are built. Nothing runs: a file that does not compile is the test.
#include <lv/all.hpp>

namespace docs_examples {

using namespace lv::units;

int clicks = 0;

//! [open]
lv::task<> open(lv::view<"arc"> arc) {
  co_await lv::animate(arc, {.value = {0, 100}}, 300 * ms);
  bool finished = co_await lv::animate(arc, {.width = {80 * px, 120 * px}}, 200 * ms);
  if (!finished) co_return;  // the arc was deleted
}
//! [open]

//! [appear]
lv::task<> appear(lv::view<"label"> label) {
  co_await lv::animate(label, {.opa = {0 * pct, 100 * pct}}, 220 * ms, lv::ease::out_quad);
  co_await lv::animate(label, {.translate_y = {0 * px, -24 * px}}, 220 * ms);
}
//! [appear]

//! [press]
lv::task<> press(lv::view<"arc"> arc) {
  co_await lv::animate(lv::in<"indicator">(arc), {.arc_width = {2 * px, 8 * px}}, 120 * ms);
  co_await lv::animate(lv::in<"knob", "pressed">(arc), {.opa = {20 * pct, 100 * pct}}, 120 * ms);
}
//! [press]

//! [count_clicks]
lv::task<> count_clicks(lv::view<"button"> button) {
  for (;;) {  // ends by itself when the button is deleted
    co_await button.next().clicked;
    co_await lv::sleep(100 * ms);
    ++clicks;
  }
}
//! [count_clicks]

//! [confirm]
lv::task<bool> confirm(lv::view<"button"> ok, lv::view<"button"> cancel) {
  co_return co_await lv::first(
    ok.next().clicked.then([] { return true; }),
    cancel.next().clicked.then([] { return false; }),
    lv::sleep(5 * sec).then([] { return false; })
  );
}
//! [confirm]

//! [chip]
template <class Design = lv::override>
constexpr auto chip = lv::box({.style = lv::look<"chip", Design>});
//! [chip]

}  // namespace docs_examples

int main() { return 0; }
