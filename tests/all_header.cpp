// The header that includes everything of CppReflectUI that is not a platform or a tool. It declares nothing of
// its own, so the test is that a file which includes it compiles and runs a screen: a damaged line in
// it, or a name that two of its headers declare, stops this file.
#include <crui/all.hpp>

namespace {

constexpr auto ui = crui::label({.text = "all"});
constinit crui::frame<64, 48> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  return root ? 0 : 1;
}
