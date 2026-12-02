// The splash screen: an orange backdrop, the slogan and the wordmark sliding in.

#include <crui/image.hpp>

#include "pages.hpp"
#include "parts.hpp"

namespace treadmill {
namespace {

constexpr auto ui = crui::group(
  {
    .size = {screen_width * px, screen_height * px},
    .style = {
      .bg_color      = tok.splash.top,
      .bg_grad_color = tok.splash.bottom,
      .bg_grad_dir   = "ver",
      .bg_opa        = tok.solid,
    },
  },
  crui::image({
    .id  = "slogan",
    .src = crui::image_file<pictures::slogan>,
    .x   = slogan_from * px,
    .y   = slogan_y * px,
  }),
  crui::image({
    .id  = "wordmark",
    .src = crui::image_file<pictures::wordmark>,
    .x   = wordmark_from * px,
    .y   = wordmark_y * px,
  })
);

constexpr crui::duration slide_time =
  1000 * ms;  // frames 0 to 200 of the original's 5000 ms timeline

crui::task<> slide_in(crui::view<"image"> picture, int from, int to) {
  co_await crui::animate(picture, {.x = {from * px, to * px}}, slide_time);
}

}  // namespace

crui::owned<crui::obj> mount_splash(crui::obj parent) {
  auto built = crui::mount<ui>(parent);
  if (!built) return {};
  crui::spawn(slide_in(built->get<"slogan">(), slogan_from, slogan_to), built->get<"slogan">());
  crui::spawn(
    slide_in(built->get<"wordmark">(), wordmark_from, wordmark_to), built->get<"wordmark">()
  );
  return crui::owned<crui::obj>{built->detach()};
}

}  // namespace treadmill
