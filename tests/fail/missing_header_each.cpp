// crui/crui.hpp alone: the error names the header of the name (crui/detail/missing.hpp).
#include <crui/crui.hpp>

struct track {
  int id;
};
constexpr int tracks = 0;
constexpr auto rows = crui::each(tracks, &track::id);
