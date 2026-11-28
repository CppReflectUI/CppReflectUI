// The page where the reader picks a drink: four tiles, the chosen one checked with a tick.

#include "drinks.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../parts/footer.hpp"
#include "../parts/header.hpp"
#include "../parts/photos.hpp"
#include "../state.hpp"

#include <lv/gesture.hpp>
#include <lv/icons.hpp>
#include <lv/look.hpp>
#include <lv/lv.hpp>
#include <lv/mode_look.hpp>
#include <lv/shown.hpp>

#include <utility>

namespace coffee {
namespace {

//! [drinks]
// For each drink, whether it is the chosen one, and whether it is not: its tile is checked, or
// shows no tick.
template <drink D>
constinit lv::computed picked{[](drink d) { return d == D; }, chosen};

template <drink D>
constinit lv::computed not_picked{[](drink d) { return d != D; }, chosen};

// A tile: the photo, the name and the price. It is checked while its drink is the chosen one, and
// shows the tick in its corner.
template <drink D>
constexpr auto tile() {
  return lv::button(
    {
      .checked    = lv::bind(picked<D>),
      .look       = lv::mode_look<"tile">,
      .on_clicked = [] { chosen = D, cup = sizes_of(D).usual; },
    },
    lv::image({.src = photos[std::to_underlying(D)]}),
    lv::group(
      {.size = {lv::size_content, lv::size_content}, .style = lv::look<"tile-text">},
      lv::label({.text = names[std::to_underlying(D)], .style = label_text}),
      lv::group(
        {.size = {lv::size_content, lv::size_content}, .style = lv::look<"price-row">},
        lv::label({.text = prices[std::to_underlying(D)], .style = price_text}),
        lv::label({.text = "€", .style = lv::look<"currency"> | currency_text})
      )
    ),
    lv::group(
      {.floating = true, .hidden = lv::bind(not_picked<D>), .look = lv::mode_look<"tick">},
      lv::icon<"check">({.style = mark_text})
    )
  );
}

constexpr auto tiles = lv::group(
  {.style = lv::look<"tiles">},
  lv::group({.style = lv::look<"tile-row">}, tile<drink::espresso>(), tile<drink::lungo>()),
  lv::group({.style = lv::look<"tile-row">}, tile<drink::cappuccino>(), tile<drink::latte>())
);

// A swipe left does what NEXT does, and a swipe down what the gear does. The page takes no drag as
// a scroll, so a drag is a swipe.
void drinks_swiped(lv::swipe way) {
  if (way == lv::swipe::left) go<screen::your_cup>();
  if (way == lv::swipe::down) go<screen::service>();
}

constexpr auto drinks = lv::group(
  {.scroll_dir = "none", .look = lv::mode_look<"page">, .on_swiped = &drinks_swiped},
  header("CHOOSE A DRINK", 1, "1 / 4", &go<screen::service>), tiles,
  footer(nothing, primary("NEXT", &go<screen::your_cup>))
);
//! [drinks]

}  // namespace

constinit const lv::page drinks_page = lv::page_of<drinks>;

}  // namespace coffee
