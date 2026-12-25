// Option lists made from an enum: the texts of the options, and some enumerators left out.
// docs/options.md walks through this file.

#include <crui/crui.hpp>

using namespace crui::units;

namespace {

enum class sheet { a4, letter, legal, a5 };

}  // namespace

//! [texts]
// The texts of an enum's options, given instead of the names of its enumerators.
template <>
struct crui::option_text<sheet> {
  static consteval const char* of(sheet s) {
    switch (s) {
      case sheet::a4:
        return "A4";
      case sheet::letter:
        return "Letter";
      case sheet::legal:
        return "Legal";
      case sheet::a5:
        return "A5";
    }
    return "";
  }
};
//! [texts]

namespace {

//! [but]
// The sheets of this printer's tray: A5 is left out, so the list has three options.
constexpr auto tray = crui::options_of<sheet, crui::but<sheet::a5>>;
//! [but]

constinit crui::state<sheet> paper{sheet::letter};

constexpr auto ui = crui::dropdown({
  .id       = "paper",
  .options  = tray,
  .selected = crui::bind(paper),
  .size     = {120 * px, 48 * px},
});

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  auto box = root->get<"paper">();
  if (box.get<"selected">() != 1) return 2;  // Letter
  paper = sheet::legal;
  if (box.get<"selected">() != 2) return 3;
  return 0;
}
