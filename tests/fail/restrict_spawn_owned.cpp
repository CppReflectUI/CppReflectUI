// A task tied to a widget needs allocation, in a project that does not allow it.
#include <crui/config.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.allow = {.allocation = false}};

#include <crui/crui.hpp>

crui::task<> work() { co_return; }

void use(crui::obj owner) {
  crui::spawn(work(), owner);
}
