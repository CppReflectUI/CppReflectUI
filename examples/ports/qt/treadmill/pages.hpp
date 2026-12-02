#pragma once

// How a page is mounted. Each page's file defines one function, and the shell calls it when the
// page is shown: a page that is not shown has no widgets.

#include <crui/crui.hpp>

namespace treadmill {

// What a page's file gives the shell: the widgets of the page under `parent`, owned.
// Empty if LVGL has no memory.
using make_page = crui::owned<crui::obj> (*)(crui::obj parent);

crui::owned<crui::obj> mount_splash(crui::obj parent);
crui::owned<crui::obj> mount_main_light(crui::obj parent);
crui::owned<crui::obj> mount_main_dark(crui::obj parent);
crui::owned<crui::obj> mount_main_sporty(crui::obj parent);

// Builds `Tree` under `parent` and hands its widgets over as one owner. Empty if LVGL has no memory.
template <const auto& Tree>
crui::owned<crui::obj> mount_page(crui::obj parent) {
  auto built = crui::mount<Tree>(parent);
  return built ? crui::owned<crui::obj>{built->detach()} : crui::owned<crui::obj>{};
}

}  // namespace treadmill
