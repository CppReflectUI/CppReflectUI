// A widget is as large pressed as it is at rest, so the statement is no part of a crui::on.
#include <crui/crui.hpp>

constexpr auto look = crui::on("pressed", crui::touch_unchecked<"a test">);
