#include <crui/list.hpp>
#include <crui/crui.hpp>
using namespace crui::units;
struct entry {
  const char* title;
};
constinit crui::list<entry, 4> entries;
constinit crui::state pan{0 * px};
constexpr auto ui = crui::group(crui::each_visible(
    entries, {.at = crui::bind(pan), .row_size = 40 * px, .rows = 3}, crui::label({.align = "center"})));
auto root = crui::mount<ui>(crui::obj{nullptr});
