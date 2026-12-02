#include <crui/list.hpp>
#include <crui/crui.hpp>
#include <vector>
struct track_id {
  int value;
};
struct track {
  track_id id;
};
const std::vector<track> tracks;
constexpr auto ui = crui::column(crui::each(tracks, &track::id, crui::label()));
