#include <crui/list.hpp>
#include <crui/crui.hpp>
using namespace crui::units;
struct entry {
  const char* title;
};
constinit crui::list<entry, 4> entries;
constinit crui::state pan{0 * px};
constinit crui::state turns{crui::counter{0}};
constexpr auto ui =
    crui::group(crui::each_visible(entries, {.at = crui::bind(turns), .row_size = 40 * px, .rows = 3}, crui::label()));
