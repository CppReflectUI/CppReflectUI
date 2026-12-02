#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track {
  int id;
  const char* title;
};
constinit crui::list<track, 4> tracks;
constexpr auto ui = crui::column(crui::each(tracks, &track::id, crui::label()));
