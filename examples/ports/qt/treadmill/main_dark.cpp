// The main screen in the "dark" look.

#include "main_page.hpp"

namespace treadmill {
namespace {

constexpr auto ui =
  main_screen<tok.theme.dark, pictures::incline_light, pictures::speed_light, look::dark>();

}  // namespace

crui::owned<crui::obj> mount_main_dark(crui::obj parent) {
  auto built = crui::mount<ui>(parent);
  if (!built) return {};
  crui::spawn(follow_runner(built->get<"runner">()), built->get<"runner">());
  return crui::owned<crui::obj>{built->detach()};
}

}  // namespace treadmill
