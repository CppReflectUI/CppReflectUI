#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track_id {
  int value;
};
struct track {
  track_id id;
  const char* title;
};
constinit crui::list<track, 4> tracks;
constexpr auto ui = crui::column[crui::each(tracks, &track::id)[crui::bar({.value = crui::bind(&track::title)})]];
