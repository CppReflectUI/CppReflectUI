#include <crui/list.hpp>
#include <crui/crui.hpp>
struct place {
  int x;
  int y;
};
struct track {
  place where;
};
constexpr auto where = crui::bind(&track::where);
