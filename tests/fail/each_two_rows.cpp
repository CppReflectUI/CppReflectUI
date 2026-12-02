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
// The [] form, which keeps compiling; the call form is each_row_then_more.
constexpr auto ui = crui::column[crui::each(tracks, &track::id)[crui::label(), crui::label()]];
