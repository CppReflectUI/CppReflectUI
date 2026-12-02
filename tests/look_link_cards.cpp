// The second file of the program: it names looks too, and mounts a tree of its own.
#include <crui/look.hpp>

#include "look_link.hpp"

namespace {

constexpr auto card = crui::box({.style = crui::look<"card"> | crui::look<"tile-print">});

}  // namespace

crui::obj mount_card(crui::obj parent) {
  auto built = crui::mount<card>(parent);
  return built ? built->detach() : crui::obj{};
}
