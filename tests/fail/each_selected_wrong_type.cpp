#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track_id {
  int value;
};
struct page {
  int value;
};
struct track {
  track_id id;
};
constinit crui::list<track, 4> tracks;
constinit crui::state current{page{0}};
constexpr auto ui = crui::column(crui::each(tracks, &track::id, {.selected = crui::bind(current)}, crui::label()));
