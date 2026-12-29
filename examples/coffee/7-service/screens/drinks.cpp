// The page where the reader picks a drink: four tiles, the chosen one checked with a tick.

#include "drinks.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../parts/footer.hpp"
#include "../parts/header.hpp"
#include "../parts/photos.hpp"
#include "../state.hpp"

#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>
#include <crui/shown.hpp>

#include <utility>

namespace coffee {
namespace {

//! [drinks]
// For each drink, whether it is the chosen one, and whether it is not: its tile is checked, or
// shows no tick.
template <drink D>
constinit crui::computed picked{[](drink d) { return d == D; }, chosen};

template <drink D>
constinit crui::computed not_picked{[](drink d) { return d != D; }, chosen};

// A tile: the photo, the name and the price. It is checked while its drink is the chosen one, and
// shows the tick in its corner.
//! [tile]
template <drink D>
constexpr auto tile() {
  return crui::button(
    {
      .checked    = crui::bind(picked<D>),
      .look       = crui::mode_look<"tile">,
      .on_clicked = [] { chosen = D, cup = sizes_of(D).usual; },
    },
    crui::image({.src = photos[std::to_underlying(D)]}),
    crui::group(
      {.clickable = false,
       .size      = {crui::size_content, crui::size_content},
       .style     = crui::look<"tile-text">},
      crui::label({.text = names[std::to_underlying(D)], .style = label_text}),
      crui::group(
        {.clickable = false,
         .size      = {crui::size_content, crui::size_content},
         .style     = crui::look<"price-row">},
        crui::label({.text = prices[std::to_underlying(D)], .style = price_text}),
        crui::label({.text = "€", .style = crui::look<"currency"> | currency_text})
      )
    ),
    crui::group(
      {.clickable = false,
       .floating  = true,
       .hidden    = crui::bind(not_picked<D>),
       .look      = crui::mode_look<"tick">},
      crui::icon<"check">({.style = mark_text})
    )
  );
}
//! [tile]

constexpr auto tiles = crui::group(
  {.style = crui::look<"tiles">},
  crui::group({.style = crui::look<"tile-row">}, tile<drink::espresso>(), tile<drink::lungo>()),
  crui::group({.style = crui::look<"tile-row">}, tile<drink::cappuccino>(), tile<drink::latte>())
);

// A swipe left does what NEXT does, and a swipe down what the gear does. The page takes no drag as
// a scroll, so a drag is a swipe.
void drinks_swiped(crui::swipe way) {
  if (way == crui::swipe::left) go<screen::your_cup>();
  if (way == crui::swipe::down) go<screen::service>();
}

constexpr auto drinks = crui::group(
  {.scroll_dir = "none", .look = crui::mode_look<"page">, .on_swiped = &drinks_swiped},
  header("CHOOSE A DRINK", 1, "1 / 4", &go<screen::service>), tiles,
  footer(nothing, primary("NEXT", &go<screen::your_cup>))
);
//! [drinks]

}  // namespace

constinit const crui::page drinks_page = crui::page_of<drinks>;

}  // namespace coffee
