// A part of CppReflectUI that needs allocation, in a project that does not allow it.
#include <crui/config.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.allow = {.allocation = false}};

#include <crui/crui.hpp>

crui::task<> work() { co_return; }

void use() {
  crui::spawn(work());
}
