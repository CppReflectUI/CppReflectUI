// A look with a size in percent, beside a drawn font and a picture: the objects that a scan of the global namespace
// would walk. A percentage in a look must not start such a scan (docs/research/look-percent.md is this note).
#include <crui/font.hpp>
#include <crui/image.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

namespace {

constexpr char tokens_json[] = {
#embed "look_tokens.json"
    , 0};
constexpr unsigned char barlow[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr unsigned char noise_png[] = {
#embed "images/noise.png"
};
constexpr auto tok = crui::tokens<tokens_json>;

}  // namespace

template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{
    .tokens = tok, .type = crui::typeface({{"Barlow", 500, barlow}})};

namespace {

constexpr auto photo = crui::image_file<noise_png>;
constexpr auto label_font = crui::font<barlow>(16 * px);

// "pct99" is a width of 99%: the percentage entry of a look.
constexpr auto ui = crui::group({.id = "page", .size = {320 * px, 240 * px}},
                              crui::box({.id = "wide", .style = crui::look<"pct99">}),
                              crui::image({.id = "photo", .src = photo}),
                              crui::label({.text = "Hello", .style = crui::style({.text_font = crui::raw(label_font)}) | crui::contrast_unchecked<"it lies on the picture">}));

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  return root ? 0 : 1;
}
