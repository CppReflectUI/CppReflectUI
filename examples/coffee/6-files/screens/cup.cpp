// The page where the reader sets the strength and the size of the cup, beside a summary of it.

#include "cup.hpp"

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

#include <mp-units/systems/si.h>

#include <algorithm>
#include <array>
#include <utility>

namespace coffee {
namespace {

using namespace lv::units;
using namespace mp_units::si::unit_symbols;

//! [cup]
// The steps of the size, and the beans, a quantity in grams, made from the strength.
constexpr auto size_step  = 10 * ml;
constexpr auto least_dose = 6 * g;  // the beans of the mildest cup
constexpr auto dose_step  = 2 * g;  // what one step of strength adds

constinit lv::computed beans{[](strength s) { return least_dose + s.value * dose_step; }, bold};

// The steppers: what each button does, and when it can go no further.
void milder() { bold = strength{std::max(mildest.value, bold.get().value - 1)}; }
void stronger() { bold = strength{std::min(strongest.value, bold.get().value + 1)}; }
void smaller() { cup = std::max(sizes_of(chosen.get()).least, cup.get() - size_step); }
void larger() { cup = std::min(sizes_of(chosen.get()).most, cup.get() + size_step); }

constinit lv::computed at_mildest{[](strength s) { return s.value <= mildest.value; }, bold};
constinit lv::computed at_strongest{[](strength s) { return s.value >= strongest.value; }, bold};
constinit lv::computed at_smallest{
  [](drink d, millilitres c) { return c <= sizes_of(d).least; }, chosen, cup
};
constinit lv::computed at_largest{
  [](drink d, millilitres c) { return c >= sizes_of(d).most; }, chosen, cup
};

// What the fields say of the values, and the chosen drink's photo.
constexpr std::array strength_words{
  "1 of 5 · Mild", "2 of 5 · Light", "3 of 5 · Medium", "4 of 5 · Strong", "5 of 5 · Intense"
};
constexpr const char* size_ranges[] = {
  "20 to 60 mL", "80 to 150 mL", "140 to 240 mL", "180 to 300 mL"
};

constinit lv::computed strength_word{[](strength s) { return strength_words[step_of(s)]; }, bold};
constinit lv::computed size_range{
  [](drink d) { return size_ranges[std::to_underlying(d)]; }, chosen
};
constinit lv::computed photo{[](drink d) { return photos[std::to_underlying(d)]; }, chosen};

// A stepper: -, what is set, +. A button that can go no further is disabled.
constexpr auto stepper(
  const lv::dependency auto& at_least, const lv::dependency auto& at_most,
  lv::tree_handler auto less, lv::tree_handler auto more, lv::tree_node auto shown
) {
  return lv::group(
    {.style = lv::look<"stepper">},
    lv::button(
      {.disabled = lv::bind(at_least), .look = lv::mode_look<"square">, .on_clicked = less},
      lv::icon<"minus">({.style = small_icons})
    ),
    shown,
    lv::button(
      {.disabled = lv::bind(at_most), .look = lv::mode_look<"square">, .on_clicked = more},
      lv::icon<"plus">({.style = small_icons})
    )
  );
}

// A field: its name and what it says of its value, over its control.
constexpr auto field(
  const char* text, const lv::dependency auto& note, lv::tree_node auto control
) {
  return lv::group(
    {.size = {100 * pct, lv::size_content}, .style = lv::look<"field">},
    lv::group(
      {.size = {100 * pct, lv::size_content}, .style = lv::look<"field-top">},
      lv::label({.text = text, .look = lv::mode_look<"overline">, .style = overline_text}),
      lv::label({.text = lv::bind(note), .style = note_text})
    ),
    control
  );
}

// The strength as five segments: a segment is checked up to the strength.
template <int I>
constinit lv::computed segment_on{[](strength s) { return s.value >= I; }, bold};

template <int I>
constexpr auto segment() {
  return lv::group({.checked = lv::bind(segment_on<I>), .look = lv::mode_look<"segment">});
}

constexpr auto segments = lv::group(
  {.style = lv::look<"segments">}, segment<1>(), segment<2>(), segment<3>(), segment<4>(),
  segment<5>()
);

constexpr auto size_value = lv::group(
  {.style = lv::look<"value">}, lv::label({.text = lv::bind(cup, "{}"), .style = numeral_text}),
  lv::label({.text = "mL", .look = lv::mode_look<"unit">, .style = body_text})
);

constexpr auto fields = lv::group(
  {.style = lv::look<"fields">},
  field("STRENGTH", strength_word, stepper(at_mildest, at_strongest, &milder, &stronger, segments)),
  field("SIZE", size_range, stepper(at_smallest, at_largest, &smaller, &larger, size_value))
);

// The summary of the cup: the chosen drink's photo, name, beans and price.
constexpr auto summary = lv::group(
  {.id = "summary", .look = lv::mode_look<"summary">},
  lv::group(
    {.size = {100 * pct, lv::size_content}, .style = lv::look<"photo-box">},
    lv::image({.id = "summary-photo", .src = lv::bind(photo)})
  ),
  lv::label({.text = lv::bind(name), .style = lv::look<"summary-name"> | label_text}),
  lv::label(
    {.text  = lv::bind(beans, "{} g of beans"),
     .look  = lv::mode_look<"beans">,
     .style = caption_text}
  ),
  lv::group({.style = lv::look<"spacer">}),
  lv::group(
    {.size = {lv::size_content, lv::size_content}, .style = lv::look<"price-row">},
    lv::label({.text = lv::bind(price), .style = numeral_text}),
    lv::label({.text = "€", .look = lv::mode_look<"unit">, .style = body_text})
  )
);

// A swipe right does what BACK does, and a swipe left what BREW does.
void cup_swiped(lv::swipe way) {
  if (way == lv::swipe::right) go<screen::drinks>();
  if (way == lv::swipe::left) go<screen::brewing>();
}

constexpr auto your_cup = lv::group(
  {.scroll_dir = "none", .look = lv::mode_look<"page">, .on_swiped = &cup_swiped},
  header("YOUR CUP", 2, "2 / 4"), lv::group({.style = lv::look<"cup">}, fields, summary),
  footer(back("BACK", &go<screen::drinks>), primary("BREW", &go<screen::brewing>))
);
//! [cup]

}  // namespace

constinit const lv::page cup_page = lv::page_of<your_cup>;

}  // namespace coffee
