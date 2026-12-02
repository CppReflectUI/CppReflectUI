// A part of CppReflectUI that needs threads, in a project that does not allow it.
#include <crui/config.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.allow = {.threads = false}};

#include <crui/crui.hpp>
#include <crui/ui_scheduler.hpp>

void use() {
  crui::ui_scheduler ui;
}
