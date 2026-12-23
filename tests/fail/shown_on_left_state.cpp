#include <crui/crui.hpp>
#include <crui/shown.hpp>

// A state has no history, so no screen ever leaves one.
enum class page { home, settings };
constinit crui::state<page> current{page::home};
constexpr auto home_ui = crui::label();
constexpr auto settings_ui = crui::label();
void left() {}
constexpr auto ui = crui::group(crui::shown(current, crui::is<page::home>(home_ui, {.on_left = &left}), crui::is<page::settings>(settings_ui)));
auto window(crui::obj on) { return crui::mount<ui>(on); }
