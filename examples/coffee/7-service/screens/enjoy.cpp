// The page of the finished cup: it lands, steam rises over it, and the machine goes back to the
// drinks on its own.

#include "enjoy.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../parts/footer.hpp"
#include "../parts/header.hpp"
#include "../state.hpp"

#include <crui/icons.hpp>
#include <crui/image.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>
#include <crui/shown.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace coffee {
namespace {

using namespace crui::units;

//! [enjoy]
// The finished cup at 3 x target, for each drink in the order of the enum: only this page shows
// it, so only this file decodes it.
constexpr unsigned char espresso_hero_png[] = {
#embed "../../assets/espresso-144.png"
};
constexpr unsigned char lungo_hero_png[] = {
#embed "../../assets/lungo-144.png"
};
constexpr unsigned char cappuccino_hero_png[] = {
#embed "../../assets/cappuccino-144.png"
};
constexpr unsigned char latte_hero_png[] = {
#embed "../../assets/latte-144.png"
};

constexpr decltype(crui::image_file<espresso_hero_png>) heroes[] = {
  crui::image_file<espresso_hero_png>,
  crui::image_file<lungo_hero_png>,
  crui::image_file<cappuccino_hero_png>,
  crui::image_file<latte_hero_png>,
};

constinit crui::computed hero{[](drink d) { return heroes[std::to_underlying(d)]; }, chosen};

// A wisp of steam: one small picture, used three times and tinted by its look.
constexpr unsigned char steam_png[] = {
#embed "../../assets/steam-96.png"
};
constexpr auto steam = crui::mask_file<steam_png>;

// A latte has no steam over it.
constinit crui::computed no_steam{[](drink d) { return d == drink::latte; }, chosen};

// The movements of the mock-up's keyframes, in percent: the cup lands from 60 percent of its size;
// a wisp grows from 90 x 60 to 150 x 110 percent of its own, is thickest at 30 percent of its loop,
// and the three start 0, 40 and 70 percent of a loop apart. LVGL counts a scale in 256ths of the
// size.
constexpr int per_cent      = 100;
constexpr int scale_whole   = 256;
constexpr int landing_scale = 60;
constexpr int wisp_from_x = 90, wisp_to_x = 150, wisp_from_y = 60, wisp_to_y = 110;
constexpr int wisp_peak = 30;
constexpr std::array wisp_starts{0, 40, 70};

constexpr int scale_of(int share) { return scale_whole * share / per_cent; }

constexpr crui::duration part_of(crui::duration whole, int share) {
  return {whole.ms * static_cast<std::uint32_t>(share) / per_cent};
}

// A wisp at its thickest: the opacity token as a percentage.
constexpr auto wisp_opa = static_cast<int>(*tok.opacity.steam * per_cent) * pct;

// The cup lands: it fades in, grows and drops into place.
crui::task<> fade_in(crui::view<"image"> cup_photo) {
  co_await crui::animate(
    cup_photo, {.opa = {0 * pct, 100 * pct}}, *tok.duration.settle, *tok.ease.back
  );
}

crui::task<> settle(crui::view<"image"> cup_photo) {
  crui::spawn(fade_in(cup_photo), cup_photo);
  crui::spawn(
    [](crui::view<"image"> landing) -> crui::task<> {
      co_await crui::animate(
        landing,
        {.scale = {scale_of(landing_scale), scale_whole}},
        *tok.duration.settle,
        *tok.ease.back
      );
    }(cup_photo),
    cup_photo
  );
  co_await crui::animate(
    cup_photo,
    {.translate_y = {sig.space._4->raw() * px, 0 * px}},
    *tok.duration.settle,
    *tok.ease.back
  );
}

// A wisp rises and grows over one loop, and fades in and out on the way.
crui::task<> drift(crui::view<"image"> wisp) {
  const auto loop = *tok.duration.steam;
  crui::spawn(
    [](crui::view<"image"> w, crui::duration span) -> crui::task<> {
      co_await crui::animate(
        w, {.scale_x = {scale_of(wisp_from_x), scale_of(wisp_to_x)}}, span, *tok.ease.in_out
      );
    }(wisp, loop),
    wisp
  );
  crui::spawn(
    [](crui::view<"image"> w, crui::duration span) -> crui::task<> {
      co_await crui::animate(
        w, {.scale_y = {scale_of(wisp_from_y), scale_of(wisp_to_y)}}, span, *tok.ease.in_out
      );
    }(wisp, loop),
    wisp
  );
  co_await crui::animate(
    wisp,
    {.translate_y = {sig.space._3->raw() * px, -sig.space._4->raw() * px}},
    loop,
    *tok.ease.in_out
  );
}

crui::task<> rise(crui::view<"image"> wisp, std::size_t nth) {
  const auto loop = *tok.duration.steam;
  co_await crui::sleep(part_of(loop, wisp_starts[nth]));
  for (;;) {
    crui::spawn(drift(wisp), wisp);
    co_await crui::animate(
      wisp, {.opa = {0 * pct, wisp_opa}}, part_of(loop, wisp_peak), *tok.ease.in_out
    );
    co_await crui::animate(
      wisp, {.opa = {wisp_opa, 0 * pct}}, part_of(loop, per_cent - wisp_peak), *tok.ease.in_out
    );
  }
}

// The name slides up into place after the cup has landed.
crui::task<> slide_up(crui::view<"label"> label) {
  co_await crui::sleep(*tok.duration.settle);
  co_await crui::animate(
    label, {.translate_y = {sig.space._3->raw() * px, 0 * px}}, *tok.duration.enter, *tok.ease.out
  );
}

// The machine goes back to the drinks on its own, as the page says.
constexpr auto back_after = 10 * sec;

crui::task<> wait_and_go_back() {
  co_await crui::sleep(back_after);
  go<screen::drinks>();
}

constexpr auto finished_cup = crui::group(
  {.style = crui::look<"hero">}, crui::image({.id = "hero", .src = crui::bind(hero)}),
  crui::image({
    .id     = "steam-1",
    .hidden = crui::bind(no_steam),
    .pivot  = {50 * pct, 100 * pct},
    .src    = steam,
    .look   = crui::mode_look<"steam steam-1">,
  }),
  crui::image({
    .id     = "steam-2",
    .hidden = crui::bind(no_steam),
    .pivot  = {50 * pct, 100 * pct},
    .src    = steam,
    .look   = crui::mode_look<"steam steam-2">,
  }),
  crui::image({
    .id     = "steam-3",
    .hidden = crui::bind(no_steam),
    .pivot  = {50 * pct, 100 * pct},
    .src    = steam,
    .look   = crui::mode_look<"steam steam-3">,
  })
);

constexpr auto ready = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"done-text">},
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"ready-row">},
    crui::group({.look = crui::mode_look<"ok">}, crui::icon<"check">({.style = mark_text})),
    crui::label({.text = "READY", .look = crui::mode_look<"ready">, .style = overline_text})
  ),
  crui::label(
    {.id = "headline", .text = crui::bind(name), .style = crui::look<"headline"> | headline_text}
  ),
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .look = crui::mode_look<"line">},
    crui::label({.text = crui::bind(cup), .style = caption_text}),
    crui::label({.text = " ·\u00A0", .style = caption_text}),
    crui::label({.text = crui::bind(strength_name), .style = caption_text}),
    crui::label({.text = " ·\u00A0", .style = caption_text}),
    crui::label({.text = crui::bind(price), .style = caption_text}),
    crui::label({.text = " €", .style = caption_text})
  ),
  crui::label(
    {.text = "Back to the drinks in 10 s", .look = crui::mode_look<"line">, .style = caption_text}
  )
);

constexpr auto enjoy = crui::group(
  {.look = crui::mode_look<"page">}, header("ENJOY", 4, "4 / 4"),
  crui::group({.style = crui::look<"done">}, finished_cup, ready),
  footer(nothing, primary("NEW DRINK", &go<screen::drinks>))
);

// What moves on the finished cup belongs to the page's widgets: leaving the page ends it.
void serve(crui::held<enjoy> page) {
  const auto cup_photo = page->get<"hero">();
  crui::spawn(settle(cup_photo), cup_photo);
  crui::spawn(rise(page->get<"steam-1">(), 0), page->get<"steam-1">());
  crui::spawn(rise(page->get<"steam-2">(), 1), page->get<"steam-2">());
  crui::spawn(rise(page->get<"steam-3">(), 2), page->get<"steam-3">());
  crui::spawn(slide_up(page->get<"headline">()), page->get<"headline">());
  crui::spawn(wait_and_go_back(), cup_photo);
}
//! [enjoy]

}  // namespace

constinit const crui::page enjoy_page = crui::page_of<enjoy, {.on_shown = &serve}>;

}  // namespace coffee
