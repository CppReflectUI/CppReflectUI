// The page of the finished cup: it lands, steam rises over it, and the machine goes back to the
// drinks on its own.

#include "enjoy.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../parts/footer.hpp"
#include "../parts/header.hpp"
#include "../state.hpp"

#include <lv/icons.hpp>
#include <lv/image.hpp>
#include <lv/look.hpp>
#include <lv/lv.hpp>
#include <lv/mode_look.hpp>
#include <lv/shown.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace coffee {
namespace {

using namespace lv::units;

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

constexpr decltype(lv::image_file<espresso_hero_png>) heroes[] = {
  lv::image_file<espresso_hero_png>,
  lv::image_file<lungo_hero_png>,
  lv::image_file<cappuccino_hero_png>,
  lv::image_file<latte_hero_png>,
};

constinit lv::computed hero{[](drink d) { return heroes[std::to_underlying(d)]; }, chosen};

// A wisp of steam: one small picture, used three times and tinted by its look.
constexpr unsigned char steam_png[] = {
#embed "../../assets/steam-96.png"
};
constexpr auto steam = lv::mask_file<steam_png>;

// A latte has no steam over it.
constinit lv::computed no_steam{[](drink d) { return d == drink::latte; }, chosen};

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

constexpr lv::duration part_of(lv::duration whole, int share) {
  return {whole.ms * static_cast<std::uint32_t>(share) / per_cent};
}

// A wisp at its thickest: the opacity token as a percentage.
constexpr auto wisp_opa = static_cast<int>(*tok.opacity.steam * per_cent) * pct;

// The cup lands: it fades in, grows and drops into place.
lv::task<> fade_in(lv::view<"image"> cup_photo) {
  co_await lv::animate(
    cup_photo, {.opa = {0 * pct, 100 * pct}}, *tok.duration.settle, *tok.ease.back
  );
}

lv::task<> settle(lv::view<"image"> cup_photo) {
  lv::spawn(fade_in(cup_photo), cup_photo);
  lv::spawn(
    [](lv::view<"image"> landing) -> lv::task<> {
      co_await lv::animate(
        landing,
        {.scale = {scale_of(landing_scale), scale_whole}},
        *tok.duration.settle,
        *tok.ease.back
      );
    }(cup_photo),
    cup_photo
  );
  co_await lv::animate(
    cup_photo,
    {.translate_y = {sig.space._4->raw() * px, 0 * px}},
    *tok.duration.settle,
    *tok.ease.back
  );
}

// A wisp rises and grows over one loop, and fades in and out on the way.
lv::task<> drift(lv::view<"image"> wisp) {
  const auto loop = *tok.duration.steam;
  lv::spawn(
    [](lv::view<"image"> w, lv::duration span) -> lv::task<> {
      co_await lv::animate(
        w, {.scale_x = {scale_of(wisp_from_x), scale_of(wisp_to_x)}}, span, *tok.ease.in_out
      );
    }(wisp, loop),
    wisp
  );
  lv::spawn(
    [](lv::view<"image"> w, lv::duration span) -> lv::task<> {
      co_await lv::animate(
        w, {.scale_y = {scale_of(wisp_from_y), scale_of(wisp_to_y)}}, span, *tok.ease.in_out
      );
    }(wisp, loop),
    wisp
  );
  co_await lv::animate(
    wisp,
    {.translate_y = {sig.space._3->raw() * px, -sig.space._4->raw() * px}},
    loop,
    *tok.ease.in_out
  );
}

lv::task<> rise(lv::view<"image"> wisp, std::size_t nth) {
  const auto loop = *tok.duration.steam;
  co_await lv::sleep(part_of(loop, wisp_starts[nth]));
  for (;;) {
    lv::spawn(drift(wisp), wisp);
    co_await lv::animate(
      wisp, {.opa = {0 * pct, wisp_opa}}, part_of(loop, wisp_peak), *tok.ease.in_out
    );
    co_await lv::animate(
      wisp, {.opa = {wisp_opa, 0 * pct}}, part_of(loop, per_cent - wisp_peak), *tok.ease.in_out
    );
  }
}

// The name slides up into place after the cup has landed.
lv::task<> slide_up(lv::view<"label"> label) {
  co_await lv::sleep(*tok.duration.settle);
  co_await lv::animate(
    label, {.translate_y = {sig.space._3->raw() * px, 0 * px}}, *tok.duration.enter, *tok.ease.out
  );
}

// The machine goes back to the drinks on its own, as the page says.
constexpr auto back_after = 10 * sec;

lv::task<> wait_and_go_back() {
  co_await lv::sleep(back_after);
  go<screen::drinks>();
}

constexpr auto finished_cup = lv::group(
  {.style = lv::look<"hero">}, lv::image({.id = "hero", .src = lv::bind(hero)}),
  lv::image({
    .id     = "steam-1",
    .hidden = lv::bind(no_steam),
    .pivot  = {50 * pct, 100 * pct},
    .src    = steam,
    .look   = lv::mode_look<"steam steam-1">,
  }),
  lv::image({
    .id     = "steam-2",
    .hidden = lv::bind(no_steam),
    .pivot  = {50 * pct, 100 * pct},
    .src    = steam,
    .look   = lv::mode_look<"steam steam-2">,
  }),
  lv::image({
    .id     = "steam-3",
    .hidden = lv::bind(no_steam),
    .pivot  = {50 * pct, 100 * pct},
    .src    = steam,
    .look   = lv::mode_look<"steam steam-3">,
  })
);

constexpr auto ready = lv::group(
  {.size = {lv::size_content, lv::size_content}, .style = lv::look<"done-text">},
  lv::group(
    {.size = {lv::size_content, lv::size_content}, .style = lv::look<"ready-row">},
    lv::group({.look = lv::mode_look<"ok">}, lv::icon<"check">({.style = mark_text})),
    lv::label({.text = "READY", .look = lv::mode_look<"ready">, .style = overline_text})
  ),
  lv::label(
    {.id = "headline", .text = lv::bind(name), .style = lv::look<"headline"> | headline_text}
  ),
  lv::group(
    {.size = {lv::size_content, lv::size_content}, .look = lv::mode_look<"line">},
    lv::label({.text = lv::bind(cup), .style = caption_text}),
    lv::label({.text = " ·\u00A0", .style = caption_text}),
    lv::label({.text = lv::bind(strength_name), .style = caption_text}),
    lv::label({.text = " ·\u00A0", .style = caption_text}),
    lv::label({.text = lv::bind(price), .style = caption_text}),
    lv::label({.text = " €", .style = caption_text})
  ),
  lv::label(
    {.text = "Back to the drinks in 10 s", .look = lv::mode_look<"line">, .style = caption_text}
  )
);

constexpr auto enjoy = lv::group(
  {.look = lv::mode_look<"page">}, header("ENJOY", 4, "4 / 4"),
  lv::group({.style = lv::look<"done">}, finished_cup, ready),
  footer(nothing, primary("NEW DRINK", &go<screen::drinks>))
);

// What moves on the finished cup belongs to the page's widgets: leaving the page ends it.
void serve(lv::held<enjoy> page) {
  const auto cup_photo = page->get<"hero">();
  lv::spawn(settle(cup_photo), cup_photo);
  lv::spawn(rise(page->get<"steam-1">(), 0), page->get<"steam-1">());
  lv::spawn(rise(page->get<"steam-2">(), 1), page->get<"steam-2">());
  lv::spawn(rise(page->get<"steam-3">(), 2), page->get<"steam-3">());
  lv::spawn(slide_up(page->get<"headline">()), page->get<"headline">());
  lv::spawn(wait_and_go_back(), cup_photo);
}
//! [enjoy]

}  // namespace

constinit const lv::page enjoy_page = lv::page_of<enjoy, {.on_shown = &serve}>;

}  // namespace coffee
