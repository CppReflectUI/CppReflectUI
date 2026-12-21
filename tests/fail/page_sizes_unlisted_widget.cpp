// A widget with no size in the list: the block of its page cannot be summed.
#include <crui/shown.hpp>

constexpr crui::detail::widget_size list[] = {{"obj", 1}};
constexpr std::size_t need = crui::detail::struct_bytes_of(list, "label");
