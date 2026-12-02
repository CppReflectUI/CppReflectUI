// A part of CppReflectUI that needs files, in a project that does not allow it.
#include <crui/config.hpp>

template <>
inline constexpr crui::config crui::cfg<crui::override>{.allow = {.files = false}};

#include <crui/crui.hpp>
#include <crui/mcp.hpp>

void use() {
  crui::mcp::server<"obj", "label"> agent{crui::screen_active()};
  agent.serve();
}
