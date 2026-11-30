#include <lv/list.hpp>
#include <lv/lv.hpp>
struct track_id {
  int value;
};
struct track {
  track_id id;
  const char* title;
};
constinit lv::list<track, 4> tracks;
// The [] form, which keeps compiling; the call form is each_row_then_more.
constexpr auto ui = lv::column[lv::each(tracks, &track::id)[lv::label(), lv::label()]];
