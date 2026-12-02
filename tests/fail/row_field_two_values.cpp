#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track_id {
  int value;
};
struct track {
  track_id id;
  crui::counter plays;
};
constinit crui::list<track, 4> tracks;
constexpr auto ui = crui::column[crui::each(tracks, &track::id)[crui::bar({.range = crui::bind(&track::plays)})]];
void f(crui::obj screen) { crui::mount<ui>(screen); }
