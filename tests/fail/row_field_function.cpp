#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track {
  const char* name() const;
};
constexpr auto name = crui::bind(&track::name);
