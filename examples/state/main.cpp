// State and bindings: values that widgets follow, values made from them, and an action that
// follows them. docs/state.md walks through this file.
//
//   state    writes state.png

#include <crui/crui.hpp>
#include <crui/png.hpp>
#include <crui/signal.hpp>

#include <mp-units/systems/si.h>

#include <type_traits>

// The look that the compiler checks the text of this program with.
template <>
inline constexpr auto crui::display_themes<crui::override> = crui::themes_of<crui::signal::dark>;

namespace {

using namespace crui::units;
using namespace mp_units::si::unit_symbols;

//! [smallest]
constinit crui::state cups{crui::counter{2}};  // a value that widgets follow

constexpr auto cups_text =
  crui::label({.text = crui::bind(cups, "{} cups")});  // shows it, and follows it
//! [smallest]

//! [typed]
enum class drink { espresso, lungo, americano };  // a choice: an enum
struct strength {                                 // a value with a name: a struct of one member
  int value;
};

constinit crui::state chosen{drink::lungo};
constinit crui::state bold{strength{3}};
constinit crui::state beans{60 * g};  // a measure: a quantity with its unit
//! [typed]

//! [computed]
using grams = decltype(beans.get());

constexpr auto least_dose = 12 * g;  // the dose of the mildest cup
constexpr auto dose_step  = 2 * g;   // what one step of strength adds

// Values made from states, and from each other. They store nothing; binding one makes it follow.
constinit crui::computed dose{[](strength s) { return least_dose + s.value * dose_step; }, bold};
constinit crui::computed needed{[](crui::counter c, grams d) { return c.value * d; }, cups, dose};
constinit crui::computed enough{[](grams n, grams b) { return n <= b; }, needed, beans};
//! [computed]

//! [effect]
grams grinder_dose{};  // what the grinder is set to: outside the screen

// An action that follows a value: it runs at start() and after every change of `needed`.
constinit crui::effect grinder{[](grams n) { grinder_dose = n; }, needed};
//! [effect]

//! [part]
// A count between two buttons. The part names its state as a template argument: a handler in a
// constant tree captures nothing, so each lambda names the state itself.
template <auto& Count>
  requires crui::dependency<std::remove_cvref_t<decltype(Count)>>
constexpr auto stepper(crui::tree_node auto shown) {
  return crui::row(
    {.flex_align = {"center", "center", "center"},
     .size       = {crui::size_content, crui::size_content}},
    crui::button({.on_clicked = [] { --Count; }}, crui::label({.text = "-"})),
    shown,
    crui::button({.on_clicked = [] { ++Count; }}, crui::label({.text = "+"}))
  );
}
//! [part]

//! [tree]
constexpr auto ui = crui::column(
  {.flex_align = {"center", "center", "center"}, .size = {320 * px, 240 * px}},
  crui::dropdown({
    .ext_click_area = 6,  // a finger may press beside the box
    .options        = crui::options_of<drink>,
    .selected       = crui::bind(chosen),
    .size           = {140 * px, 36 * px},
  }),
  stepper<cups>(cups_text),
  crui::slider({
    .ext_click_area = 20,  // a finger may press beside the thin bar
    .range          = {1, 5},
    .value          = crui::bind(bold),
    .width          = 200 * px,
  }),                                                        // follows, and writes back
  crui::label({.text = crui::bind(dose)}),                   // a quantity shows its unit: "18 g"
  crui::label({.text = crui::bind(needed, "{} g in all")}),  // a format shows the number only
  crui::label({.hidden = crui::bind(enough), .text = "Not enough beans"})
);
//! [tree]

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  //! [start]
  grinder.start();  // runs now, and after every change of `needed`
  //! [start]
  //! [change]
  cups = crui::counter{4};  // the count, the total, the warning and the grinder follow
  //! [change]
  app.step();
  if (grinder_dose != needed.get() || enough.get()) return 2;
  return crui::write_png(display.screen(), "state.png") ? 0 : 3;
}
