#include <crui/list.hpp>
#include <crui/crui.hpp>
#include <string_view>
struct track {
  std::string_view title;
};
constexpr auto title = crui::bind(&track::title);
