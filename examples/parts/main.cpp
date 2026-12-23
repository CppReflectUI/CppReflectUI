// Reusable parts: functions that return a piece of tree and constrain their parameters
// with the public concepts. docs/concepts.md walks through this file.
//
//   parts    builds the screen; tests/handlers.cpp presses the buttons of such parts

#include <crui/crui.hpp>
#include <crui/signal_type.hpp>

using namespace crui::units;

// The look that the compiler checks the text of this program with.
template <>
inline constexpr auto crui::display_themes<crui::override> =
  crui::themes_of<crui::signal::dark_with_type>;

namespace {

constexpr auto text       = crui::signal::type_tokens.text;
constexpr auto title_font = crui::signal::type(text.title);

//! [state]
constinit crui::state copies{crui::counter{1}};
constinit crui::state pages{crui::counter{1}};

void fewer_copies() {
  copies.update([](crui::counter c) { return --c; });
}
void more_copies() {
  copies.update([](crui::counter c) { return ++c; });
}
//! [state]

//! [parts]
// A heading in a font that a style accepts: a typeface's font, crui::raw(font) or crui::bind(font).
constexpr auto heading(const char* name, const crui::font_value auto& font) {
  return crui::label({
    .text  = name,
    .style = {.text_font = font},
  });
}

// A number with a button on each side. The state is any state or computed; the handlers are
// functions or lambdas that capture nothing.
constexpr auto spin_box(
  const char* name, const crui::dependency auto& count, crui::tree_handler auto fewer,
  crui::tree_handler auto more
) {
  return crui::row(
    {.flex_align = {"start", "center", "center"}, .size = {300 * px, crui::size_content}},
    crui::label({.flex_grow = 1, .text = name}),
    crui::button({.on_clicked = fewer}, crui::label({.text = "-"})),
    crui::label({.text = crui::bind(count, "{}")}),
    crui::button({.on_clicked = more}, crui::label({.text = "+"}))
  );
}

// The same with the state as a template argument: the lambdas name it, and the part needs
// no handler parameters.
template <auto& Count>
  requires crui::dependency<std::remove_cvref_t<decltype(Count)>>
constexpr auto counting_spin_box(const char* name) {
  return spin_box(
    name,
    Count,
    [] { Count.update([](crui::counter c) { return --c; }); },
    [] { Count.update([](crui::counter c) { return ++c; }); }
  );
}

// A box around any piece of tree.
constexpr auto card(crui::tree_node auto content) {
  return crui::box({.flex_flow = "column", .size = {320 * px, crui::size_content}}, content);
}
//! [parts]

//! [tree]
constexpr auto ui = card(
  crui::column(
    {}, heading("Print", title_font), spin_box("Copies", copies, &fewer_copies, &more_copies),
    counting_spin_box<pages>("Pages")
  )
);
//! [tree]

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  return 0;
}
