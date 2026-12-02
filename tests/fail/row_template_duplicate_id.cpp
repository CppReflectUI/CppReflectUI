#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track_id {
  int value;
};
struct track {
  track_id id;
};
constinit crui::list<track, 4> tracks;
constexpr auto ui = crui::column[crui::each(tracks, &track::id)[crui::row[crui::label({.id = "a"}), crui::label({.id = "a"})]]];
void f(crui::obj screen) { crui::mount<ui>(screen); }
