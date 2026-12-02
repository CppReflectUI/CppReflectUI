// The page where the reader sets the strength and the size of the cup, beside a summary of it.

#include "cup.hpp"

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

#include <mp-units/systems/si.h>

#include <algorithm>
#include <array>
#include <utility>

namespace coffee {
namespace {

using namespace crui::units;
using namespace mp_units::si::unit_symbols;

//! [cup]
// The steps of the size, and the beans, a quantity in grams, made from the strength.
constexpr auto size_step  = 10 * ml;
constexpr auto least_dose = 6 * g;  // the beans of the mildest cup
constexpr auto dose_step  = 2 * g;  // what one step of strength adds

constinit crui::computed beans{[](strength s) { return least_dose + s.value * dose_step; }, bold};

// The steppers: what each button does, and when it can go no further.
void milder() { bold = strength{std::max(mildest.value, bold.get().value - 1)}; }
void stronger() { bold = strength{std::min(strongest.value, bold.get().value + 1)}; }
void smaller() { cup = std::max(sizes_of(chosen.get()).least, cup.get() - size_step); }
void larger() { cup = std::min(sizes_of(chosen.get()).most, cup.get() + size_step); }

constinit crui::computed at_mildest{[](strength s) { return s.value <= mildest.value; }, bold};
constinit crui::computed at_strongest{[](strength s) { return s.value >= strongest.value; }, bold};
constinit crui::computed at_smallest{
  [](drink d, millilitres c) { return c <= sizes_of(d).least; }, chosen, cup
};
constinit crui::computed at_largest{
  [](drink d, millilitres c) { return c >= sizes_of(d).most; }, chosen, cup
};

// What the fields say of the values, and the chosen drink's photo.
constexpr std::array strength_words{
  "1 of 5 · Mild", "2 of 5 · Light", "3 of 5 · Medium", "4 of 5 · Strong", "5 of 5 · Intense"
};
constexpr const char* size_ranges[] = {
  "20 to 60 mL", "80 to 150 mL", "140 to 240 mL", "180 to 300 mL"
};

constinit crui::computed strength_word{[](strength s) { return strength_words[step_of(s)]; }, bold};
constinit crui::computed size_range{
  [](drink d) { return size_ranges[std::to_underlying(d)]; }, chosen
};
constinit crui::computed photo{[](drink d) { return photos[std::to_underlying(d)]; }, chosen};

// A stepper: -, what is set, +. A button that can go no further is disabled.
constexpr auto stepper(
  const crui::dependency auto& at_least, const crui::dependency auto& at_most,
  crui::tree_handler auto less, crui::tree_handler auto more, crui::tree_node auto shown
) {
  return crui::group(
    {.style = crui::look<"stepper">},
    crui::button(
      {.disabled = crui::bind(at_least), .look = crui::mode_look<"square">, .on_clicked = less},
      crui::icon<"minus">({.style = small_icons})
    ),
    shown,
    crui::button(
      {.disabled = crui::bind(at_most), .look = crui::mode_look<"square">, .on_clicked = more},
      crui::icon<"plus">({.style = small_icons})
    )
  );
}

// A field: its name and what it says of its value, over its control.
constexpr auto field(
  const char* text, const crui::dependency auto& note, crui::tree_node auto control
) {
  return crui::group(
    {.size = {100 * pct, crui::size_content}, .style = crui::look<"field">},
    crui::group(
      {.size = {100 * pct, crui::size_content}, .style = crui::look<"field-top">},
      crui::label({.text = text, .look = crui::mode_look<"overline">, .style = overline_text}),
      crui::label({.text = crui::bind(note), .style = note_text})
    ),
    control
  );
}

// The strength as five segments: a segment is checked up to the strength.
template <int I>
constinit crui::computed segment_on{[](strength s) { return s.value >= I; }, bold};

template <int I>
constexpr auto segment() {
  return crui::group({.checked = crui::bind(segment_on<I>), .look = crui::mode_look<"segment">});
}

constexpr auto segments = crui::group(
  {.style = crui::look<"segments">}, segment<1>(), segment<2>(), segment<3>(), segment<4>(),
  segment<5>()
);

constexpr auto size_value = crui::group(
  {.style = crui::look<"value">},
  crui::label({.text = crui::bind(cup, "{}"), .style = numeral_text}),
  crui::label({.text = "mL", .look = crui::mode_look<"unit">, .style = body_text})
);

constexpr auto fields = crui::group(
  {.style = crui::look<"fields">},
  field("STRENGTH", strength_word, stepper(at_mildest, at_strongest, &milder, &stronger, segments)),
  field("SIZE", size_range, stepper(at_smallest, at_largest, &smaller, &larger, size_value))
);

// The summary of the cup: the chosen drink's photo, name, beans and price.
constexpr auto summary = crui::group(
  {.id = "summary", .look = crui::mode_look<"summary">},
  crui::group(
    {.size = {100 * pct, crui::size_content}, .style = crui::look<"photo-box">},
    crui::image({.id = "summary-photo", .src = crui::bind(photo)})
  ),
  crui::label({.text = crui::bind(name), .style = crui::look<"summary-name"> | label_text}),
  crui::label(
    {.text  = crui::bind(beans, "{} g of beans"),
     .look  = crui::mode_look<"beans">,
     .style = caption_text}
  ),
  crui::group({.style = crui::look<"spacer">}),
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"price-row">},
    crui::label({.text = crui::bind(price), .style = numeral_text}),
    crui::label({.text = "€", .look = crui::mode_look<"unit">, .style = body_text})
  )
);

// A swipe right does what BACK does, and a swipe left what BREW does.
void cup_swiped(crui::swipe way) {
  if (way == crui::swipe::right) go<screen::drinks>();
  if (way == crui::swipe::left) go<screen::brewing>();
}

constexpr auto your_cup = crui::group(
  {.scroll_dir = "none", .look = crui::mode_look<"page">, .on_swiped = &cup_swiped},
  header("YOUR CUP", 2, "2 / 4"), crui::group({.style = crui::look<"cup">}, fields, summary),
  footer(back("BACK", &go<screen::drinks>), primary("BREW", &go<screen::brewing>))
);
//! [cup]

}  // namespace

constinit const crui::page cup_page = crui::page_of<your_cup>;

}  // namespace coffee
