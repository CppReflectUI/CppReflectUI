// A style value follows a state, not a field of a row.
#include <crui/crui.hpp>
#include <crui/list.hpp>

struct track_id {
  int value;
};
struct track {
  track_id id;
  lv_text_align_t side;
};
constinit crui::list<track, 4> tracks;
constexpr auto ui = crui::column(
  crui::each(tracks, &track::id, crui::label({.style = crui::style({.text_align = crui::bind(&track::side)})}))
);
constinit crui::frame<100, 100> frame;

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
}
