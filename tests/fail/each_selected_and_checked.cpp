#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track_id {
  int value;
};
struct track {
  track_id id;
  bool done;
};
constinit crui::list<track, 4> tracks;
constinit crui::state current{track_id{0}};
constexpr auto ui = crui::column(crui::each(tracks, &track::id, {.selected = crui::bind(current)},
                                       crui::button({.checked = crui::bind(&track::done)})));
void f(crui::obj screen) { crui::mount<ui>(screen); }
