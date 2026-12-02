#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track {
  int plays;
};
constexpr auto plays = crui::bind(&track::plays, "{} plays");
