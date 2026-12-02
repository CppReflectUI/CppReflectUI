#include <crui/crui.hpp>
enum class page { home, settings };
constexpr auto a = crui::label();
constexpr auto arm = crui::is<page::home>(a);
