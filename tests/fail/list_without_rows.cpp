#include <crui/list.hpp>
#include <crui/crui.hpp>
struct track_id {
  int value;
};
struct track {
  track_id id;
};
constinit crui::list<track, 0> tracks;
