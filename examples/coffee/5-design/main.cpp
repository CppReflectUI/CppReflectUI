// Step 5 of the coffee machine tutorial (docs/tutorial.md): a design system.
// The program of step 4 in Signal's colours, with icons. The token file names Signal's colours
// instead of copying them, and each look with a colour follows the mode (design.hpp). The icons
// are a tick on the chosen tile and before READY, a chevron on BACK, and minus and plus on the
// steppers: characters of Phosphor's font, drawn with the machine's own typeface.
//
//   coffee_5    checks the screens as step 4 does, then writes coffee_5.png (the drinks),
//               coffee_5_cup.png (the cup) and coffee_5_enjoy.png (the finished cup)

#include "design.hpp"

#include <crui/gesture.hpp>
#include <crui/icons.hpp>
#include <crui/image.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>
#include <crui/png.hpp>
#include <crui/pointer.hpp>
#include <crui/shown.hpp>
#include <crui/signal.hpp>

#include <mp-units/systems/si.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace coffee {

using namespace crui::units;
using namespace mp_units::si::unit_symbols;

//! [fonts]
// The fonts of the typography tokens. The compiler draws each font from the machine's typeface in
// a file of its own (font_*.cpp), and the styles that need it name it: a note is set in the
// overline's face, without its tracking. The condensed face sets figures and names in capitals
// only, so it holds those characters.
constexpr auto caption_font  = crui::font_of<"text.caption">;
constexpr auto body_font     = crui::font_of<"text.body">;
constexpr auto title_font    = crui::font_of<"text.title">;
constexpr auto currency_font = crui::font_of<"text.currency">;
constexpr auto label_font    = crui::font_of<"text.label">;
constexpr auto overline_font = crui::font_of<"text.overline">;
constexpr auto price_font    = crui::font_of<"text.price">;
constexpr auto numeral_font  = crui::font_of<"text.numeral">;
constexpr auto seconds_font  = crui::font_of<"text.numeral-large">;
constexpr auto mark_font     = crui::font_of<"icon.mark">;
constexpr auto small_icon    = crui::font_of<"icon.small">;

constexpr auto title_text    = crui::style({.text_font = title_font}) | tok.text.title;
constexpr auto label_text    = crui::style({.text_font = label_font}) | tok.text.label;
constexpr auto fact_text     = crui::style({.text_font = label_font});
constexpr auto price_text    = crui::style({.text_font = price_font});
constexpr auto caption_text  = crui::style({.text_font = caption_font});
constexpr auto currency_text = crui::style({.text_font = currency_font});
constexpr auto note_text     = crui::style({.text_font = overline_font}) | tok.text.note;
constexpr auto numeral_text  = crui::style({.text_font = numeral_font});
constexpr auto body_text     = crui::style({.text_font = body_font});
constexpr auto overline_text = crui::style({.text_font = overline_font}) | tok.text.overline;
constexpr auto headline_text = crui::style({.text_font = numeral_font}) | tok.text.headline;
constexpr auto seconds_text  = crui::style({.text_font = seconds_font}) | tok.text.numeral_large;
constexpr auto mark_text     = crui::style({.text_font = mark_font});
constexpr auto small_icons   = crui::style({.text_font = small_icon});
//! [fonts]

//! [state]
// What the reader chooses.
enum class drink { espresso, lungo, cappuccino, latte };

constinit crui::state chosen{drink::espresso};

// For each drink, whether it is the chosen one: a value made from the state.
template <drink D>
constinit crui::computed picked{[](drink d) { return d == D; }, chosen};
//! [state]

//! [values]
// The strength of a cup, from 1 to 5: a struct of one member says what the number is.
struct strength {
  int value;
};

constexpr strength mildest{1};
constexpr strength strongest{5};

// The size, a quantity in millilitres, within what the drink can be made in.
constexpr auto ml = mp_units::si::milli<mp_units::si::litre>;
using millilitres = decltype(40 * ml);

struct cup_sizes {
  millilitres least, usual, most;
};
constexpr cup_sizes sizes[] = {
  {20 * ml, 40 * ml, 60 * ml},
  {80 * ml, 110 * ml, 150 * ml},
  {140 * ml, 180 * ml, 240 * ml},
  {180 * ml, 240 * ml, 300 * ml},
};
constexpr auto size_step = 10 * ml;

constexpr cup_sizes sizes_of(drink d) { return sizes[std::to_underlying(d)]; }

constinit crui::state bold{strength{3}};
constinit crui::state cup{sizes_of(drink::espresso).usual};

// The beans, a quantity in grams, made from the strength.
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
//! [values]

//! [screens]
// Where the machine is: one page for each screen, and a button that goes to one.
enum class screen { drinks, your_cup, brewing, enjoy };

constinit crui::state<screen> current{screen::drinks};

template <screen To>
void go() {
  current = To;
}
//! [screens]

//! [photos]
// A photo of each drink, cut out, at 1.5 x target for a tile and at 3 x target for the finished
// cup: the compiler decodes them.
constexpr unsigned char espresso_png[] = {
#embed "../assets/espresso-72.png"
};
constexpr unsigned char lungo_png[] = {
#embed "../assets/lungo-72.png"
};
constexpr unsigned char cappuccino_png[] = {
#embed "../assets/cappuccino-72.png"
};
constexpr unsigned char latte_png[] = {
#embed "../assets/latte-72.png"
};
constexpr unsigned char espresso_hero_png[] = {
#embed "../assets/espresso-144.png"
};
constexpr unsigned char lungo_hero_png[] = {
#embed "../assets/lungo-144.png"
};
constexpr unsigned char cappuccino_hero_png[] = {
#embed "../assets/cappuccino-144.png"
};
constexpr unsigned char latte_hero_png[] = {
#embed "../assets/latte-144.png"
};

// What the screens show of each drink, in the order of the enum.
constexpr decltype(crui::image_file<espresso_png>) photos[] = {
  crui::image_file<espresso_png>,
  crui::image_file<lungo_png>,
  crui::image_file<cappuccino_png>,
  crui::image_file<latte_png>,
};
constexpr decltype(crui::image_file<espresso_hero_png>) heroes[] = {
  crui::image_file<espresso_hero_png>,
  crui::image_file<lungo_hero_png>,
  crui::image_file<cappuccino_hero_png>,
  crui::image_file<latte_hero_png>,
};
constexpr const char* names[]       = {"ESPRESSO", "LUNGO", "CAPPUCCINO", "LATTE"};
constexpr const char* drink_names[] = {"Espresso", "Lungo", "Cappuccino", "Latte"};
constexpr const char* prices[]      = {"2.20", "2.40", "3.10", "3.40"};

// The chosen drink's photos, name and price.
constinit crui::computed photo{[](drink d) { return photos[std::to_underlying(d)]; }, chosen};
constinit crui::computed hero{[](drink d) { return heroes[std::to_underlying(d)]; }, chosen};
constinit crui::computed name{[](drink d) { return names[std::to_underlying(d)]; }, chosen};
constinit crui::computed drink_name{
  [](drink d) { return drink_names[std::to_underlying(d)]; }, chosen
};
constinit crui::computed price{[](drink d) { return prices[std::to_underlying(d)]; }, chosen};

// What the fields say of the values.
constexpr std::array strength_words{
  "1 of 5 · Mild", "2 of 5 · Light", "3 of 5 · Medium", "4 of 5 · Strong", "5 of 5 · Intense"
};
constexpr std::array strength_names{"Mild", "Light", "Medium", "Strong", "Intense"};
constexpr const char* size_ranges[] = {
  "20 to 60 mL", "80 to 150 mL", "140 to 240 mL", "180 to 300 mL"
};

constexpr std::size_t step_of(strength s) {
  return static_cast<std::size_t>(s.value - mildest.value);
}

constinit crui::computed strength_word{[](strength s) { return strength_words[step_of(s)]; }, bold};
constinit crui::computed strength_name{[](strength s) { return strength_names[step_of(s)]; }, bold};
constinit crui::computed size_range{
  [](drink d) { return size_ranges[std::to_underlying(d)]; }, chosen
};
//! [photos]

//! [parts]
// The header: the title top left, and the step top right as dots and "n / 4".
constexpr auto dot(bool on) {
  return crui::group({.look = on ? crui::mode_look<"dot dot-on"> : crui::mode_look<"dot">});
}

constexpr auto header(const char* title, int step, const char* count) {
  return crui::group(
    {.id = "header", .style = crui::look<"header">},
    crui::label({.id = "title", .text = title, .style = crui::look<"title"> | title_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"dots">},
      dot(step >= 1),
      dot(step >= 2),
      dot(step >= 3),
      dot(step >= 4),
      crui::label({.text = count, .look = crui::mode_look<"step">, .style = caption_text})
    )
  );
}

// The footer: going back bottom left, after a chevron, going on bottom right.
constexpr auto back(const char* text, crui::tree_handler auto go_to) {
  return crui::button(
    {.look = crui::mode_look<"ghost">, .on_clicked = go_to},
    crui::icon<"caret-left">({.style = small_icons}),
    crui::label({.text = text, .style = label_text})
  );
}

constexpr auto primary(const char* text, crui::tree_handler auto go_to) {
  return crui::button(
    {.look = crui::mode_look<"primary">, .on_clicked = go_to},
    crui::label({.text = text, .style = label_text})
  );
}

// A button with an outline: what stops something, where going back would be.
constexpr auto outline(const char* text, crui::tree_handler auto go_to) {
  return crui::button(
    {.look = crui::mode_look<"outline">, .on_clicked = go_to},
    crui::label({.text = text, .style = label_text})
  );
}

// A place in the footer with nothing in it.
constexpr auto nothing = crui::group({.size = {crui::size_content, crui::size_content}});

constexpr auto footer(crui::tree_node auto left, crui::tree_node auto right) {
  return crui::group({.id = "footer", .style = crui::look<"footer">}, left, right);
}
//! [parts]

//! [drinks]
// For each drink, whether it is not the chosen one: its tile shows no tick.
template <drink D>
constinit crui::computed not_picked{[](drink d) { return d != D; }, chosen};

// A tile: the photo, the name and the price. It is checked while its drink is the chosen one, and
// shows the tick in its corner.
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

constexpr auto tiles = crui::group(
  {.style = crui::look<"tiles">},
  crui::group({.style = crui::look<"tile-row">}, tile<drink::espresso>(), tile<drink::lungo>()),
  crui::group({.style = crui::look<"tile-row">}, tile<drink::cappuccino>(), tile<drink::latte>())
);

// A swipe left does what NEXT does. The page takes no drag as a scroll, so a sideways drag is a swipe.
void drinks_swiped(crui::swipe way) {
  if (way == crui::swipe::left) go<screen::your_cup>();
}

constexpr auto drinks = crui::group(
  {.scroll_dir = "none", .look = crui::mode_look<"page">, .on_swiped = &drinks_swiped},
  header("CHOOSE A DRINK", 1, "1 / 4"), tiles,
  footer(nothing, primary("NEXT", &go<screen::your_cup>))
);
//! [drinks]

//! [cup]
//! [icons]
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
//! [icons]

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

//! [brewing]
// How long each drink brews, in the order of the enum: a value of the program, in seconds.
using seconds                  = decltype(1 * s);
constexpr seconds brew_times[] = {25 * s, 35 * s, 45 * s, 50 * s};

constexpr seconds brew_time(drink d) { return brew_times[std::to_underlying(d)]; }

constinit crui::state<seconds> left{brew_time(drink::espresso)};

// What the machine is doing, by how much of the time has gone: grinding for the first fifth,
// extracting up to nine tenths, then finishing.
constexpr const char* stage_at(seconds gone, seconds total) {
  if (gone * 5 < total) return "GRINDING";
  if (gone * 10 < total * 9) return "EXTRACTING";
  return "FINISHING";
}

constinit crui::computed stage{
  [](drink d, seconds still) { return stage_at(brew_time(d) - still, brew_time(d)); }, chosen, left
};

// The ring counts in hundredths of the brewing.
constexpr int ring_full = 100;

constexpr int filled(seconds gone, seconds total) {
  return gone.numerical_value_in(s) * ring_full / total.numerical_value_in(s);
}

// Each second moves the ring on for a second and counts one down; at the end the cup is ready.
crui::task<> count_down(crui::view<"arc"> ring) {
  const seconds total = brew_time(chosen.get());
  for (left = total; left.get() > 0 * s; left -= 1 * s) {
    const seconds gone = total - left.get();
    co_await crui::animate(
      ring, {.value = {filled(gone, total), filled(gone + 1 * s, total)}}, 1 * sec
    );
  }
  go<screen::enjoy>();
}

// A finger that stays on the ring for a second cancels; one that leaves sooner does not.
crui::task<> hold_to_cancel(crui::view<"obj"> ring) {
  while (!co_await crui::hold(ring, 1 * sec)) {
  }
  go<screen::your_cup>();
}

constexpr auto ring = crui::group(
  {.id = "ring-box", .style = crui::look<"ring-box">},
  crui::arc({
    .id        = "ring",
    .bg_angles = {0 * crui::deg, 360 * crui::deg},
    .clickable = false,
    .range     = {0, ring_full},
    .rotation  = 270 * crui::deg,
    .value     = 0,
    .look      = crui::mode_look<"ring">,
    .style = crui::style({.arc_rounded = false}) | crui::on("indicator", {.arc_rounded = false}),
  }),
  // The middle passes a press on to the ring's box, which the hold waits on.
  crui::group(
    {.clickable = false, .style = crui::look<"ring-centre">},
    crui::label({.text = crui::bind(left, "{}"), .style = seconds_text}),
    crui::label(
      {.text = "SECONDS LEFT", .look = crui::mode_look<"seconds-label">, .style = overline_text}
    )
  )
);

// A fact of the cup: its name, and its value.
constexpr auto fact(const char* what, const crui::dependency auto& value) {
  return crui::group(
    {.size = {100 * pct, crui::size_content}, .look = crui::mode_look<"fact">},
    crui::label({.text = what, .look = crui::mode_look<"fact-name">, .style = body_text}),
    crui::label({.text = crui::bind(value), .style = fact_text})
  );
}

constexpr auto side = crui::group(
  {.size = {100 * pct, crui::size_content}, .style = crui::look<"side">},
  crui::group(
    {.size = {100 * pct, crui::size_content}, .style = crui::look<"stage">},
    crui::label({.text = "NOW", .look = crui::mode_look<"overline">, .style = overline_text}),
    crui::label({.id = "stage", .text = crui::bind(stage), .style = label_text})
  ),
  crui::group(
    {.size = {100 * pct, crui::size_content}, .style = crui::look<"facts">},
    fact("Drink", drink_name), fact("Strength", strength_name), fact("Size", cup)
  )
);

// The brewing takes no swipe: the page keeps the swipes of what lies in it and does nothing with
// them. Only the hold of the ring, or CANCEL, stops it.
constexpr auto brewing = crui::group(
  {.gesture_bubble = false, .look = crui::mode_look<"page">}, header("BREWING", 3, "3 / 4"),
  crui::group({.style = crui::look<"brew">}, ring, side),
  footer(outline("CANCEL", &go<screen::your_cup>), nothing)
);

// The tasks of the brewing belong to the ring: leaving the page ends them.
void start_brewing(crui::held<brewing> page) {
  crui::spawn(count_down(page->get<"ring">()), page->get<"ring">());
  crui::spawn(hold_to_cancel(page->get<"ring-box">()), page->get<"ring-box">());
}
//! [brewing]

//! [enjoy]
// A wisp of steam: one small picture, used three times and tinted by its look.
constexpr unsigned char steam_png[] = {
#embed "../assets/steam-96.png"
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
    {.translate_y = {crui::signal::day_tokens.space._4->raw() * px, 0 * px}},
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
    {.translate_y =
       {crui::signal::day_tokens.space._3->raw() * px,
        -crui::signal::day_tokens.space._4->raw() * px}},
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
    label,
    {.translate_y = {crui::signal::day_tokens.space._3->raw() * px, 0 * px}},
    *tok.duration.enter,
    *tok.ease.out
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

//! [pages]
// The page of the current screen. Going on, the new page slides in from the right and the old one
// out to the left; going back, to an earlier screen of the enum, the other way. The time and the
// curve are the token file's.
constexpr auto width = tok.size.screen_width->raw();
constexpr auto slide_in =
  crui::transition({.x = {width * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto slide_out =
  crui::transition({.x = {0 * px, -width * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_in =
  crui::transition({.x = {-width * px, 0 * px}}, *tok.duration.enter, *tok.ease.out);
constexpr auto back_out =
  crui::transition({.x = {0 * px, width * px}}, *tok.duration.enter, *tok.ease.out);

constexpr auto ui = crui::group(
  crui::shown(
    current, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out},
    crui::is<screen::drinks>(drinks), crui::is<screen::your_cup>(your_cup),
    crui::is<screen::brewing>(brewing, {.on_shown = &start_brewing}),
    crui::is<screen::enjoy>(enjoy, {.on_shown = &serve})
  )
);
//! [pages]

// The display's memory: the screen of the token file, size.screen-width x size.screen-height.
constinit crui::frame<tok.size.screen_width->raw(), tok.size.screen_height->raw()> frame;

// Moves the clock on by 10 ms and draws, `count` times.
void steps(crui::application& app, int count) {
  for (int i = 0; i < count; ++i) app.advance(10 * crui::ms), app.step();
}

//! [checks]
// Where the tokens put the middle of the ring: the left margin plus half the ring, and the middle
// of the content between the header and the gap above the footer.
constexpr crui::point ring_middle{
  tok.layout.margin->raw() + tok.size.ring->raw() / 2,
  tok.layout.header_height->raw() +
    (tok.size.screen_height->raw() - tok.layout.header_height->raw() -
     tok.layout.footer_height->raw() - tok.layout.gap->raw()) /
      2,
};

// The screens of the mock-up that show icons: the drinks with the espresso chosen, and its cup at
// strength 4 of 5 and 40 mL, once the page has slid in.
int picture_the_icons(crui::application& app, crui::obj screen) {
  if (!crui::write_png(screen, "coffee_5.png")) return 3;
  bold = strength{4};
  go<screen::your_cup>();
  steps(app, 30);
  if (!crui::write_png(screen, "coffee_5_cup.png")) return 3;
  go<screen::drinks>();
  steps(app, 30);
  return 0;
}

// The mock-up's cup brews: a cappuccino, Medium, 180 mL, until 20 of its 45 seconds are left. The
// ring is then 55 percent full, and the machine is extracting.
int brew_like_the_mock_up(crui::application& app) {
  chosen = drink::cappuccino, cup = sizes_of(drink::cappuccino).usual, bold = strength{3};
  go<screen::brewing>();
  for (int i = 0; i < 3000 && left.get() != 20 * s; ++i) steps(app, 1);
  if (left.get() != 20 * s) return 2;
  return std::string_view{stage.get()} == "EXTRACTING" ? 0 : 2;
}

// A finger lifted before the second does not cancel; one that stays a second does.
int hold_the_ring(crui::application& app, crui::pointer<>& finger) {
  finger.press(ring_middle);
  steps(app, 40);
  finger.release();
  steps(app, 10);
  if (current.get() != screen::brewing) return 9;
  finger.press(ring_middle);
  steps(app, 120);
  finger.release();
  steps(app, 10);
  return current.get() == screen::your_cup ? 0 : 10;
}

// A swipe: the finger goes down at `from`, moves sideways a quarter of a target in each of six
// reads of LVGL (one and a half targets, past LVGL's 50 px), left when `way` is negative, and lifts.
constexpr int swipe_reads = 6;
constexpr int swipe_step  = crui::signal::day_tokens.size.target->raw() / 4;

void swipe(crui::application& app, crui::pointer<>& finger, crui::point from, int way) {
  finger.press(from);
  steps(app, 1);
  for (int i = 1; i <= swipe_reads; ++i) {
    finger.move({from.x + way * i, from.y});
    steps(app, 1);
  }
  finger.release();
  steps(app, 1);
}

constexpr crui::point header_middle{width / 2, tok.layout.header_height->raw() / 2};

// A swipe either way leaves the brewing where it is.
int swipe_while_brewing(crui::application& app, crui::pointer<>& finger) {
  swipe(app, finger, header_middle, swipe_step);
  swipe(app, finger, header_middle, -swipe_step);
  steps(app, 30);
  return current.get() == screen::brewing ? 0 : 13;
}

// From the cup, a swipe right goes back to the drinks, a swipe left on to the cup, and one more on
// to the brewing.
int swipe_back_and_on(crui::application& app, crui::pointer<>& finger) {
  steps(app, 30);  // past the slide back to the cup
  swipe(app, finger, header_middle, swipe_step);
  steps(app, 30);
  if (current.get() != screen::drinks) return 14;
  swipe(app, finger, header_middle, -swipe_step);
  steps(app, 30);
  if (current.get() != screen::your_cup) return 14;
  swipe(app, finger, header_middle, -swipe_step);
  return current.get() == screen::brewing ? 0 : 14;
}

// Brewed to the end, the cup is ready; ten seconds later the machine shows the drinks again.
int brew_to_the_end(crui::application& app) {
  for (int i = 0; i < 5000 && current.get() != screen::enjoy; ++i) steps(app, 1);
  return current.get() == screen::enjoy ? 0 : 11;
}
//! [checks]

}  // namespace coffee

int main() {
  crui::application app;
  crui::display display{app, coffee::frame};
  auto root = crui::mount<coffee::ui>(display.screen());
  if (!root) return 1;
  crui::pointer finger{display};
  coffee::steps(app, 5);  // past the first refresh
  if (display.screen().get<"width">() != coffee::width) return 8;

  if (const int wrong = coffee::picture_the_icons(app, display.screen())) return wrong;
  if (const int wrong = coffee::brew_like_the_mock_up(app)) return wrong;
  if (const int wrong = coffee::swipe_while_brewing(app, finger)) return wrong;
  if (const int wrong = coffee::hold_the_ring(app, finger)) return wrong;
  if (const int wrong = coffee::swipe_back_and_on(app, finger)) return wrong;
  if (const int wrong = coffee::brew_to_the_end(app)) return wrong;

  // The cup has landed and the name is in place: the picture of the finished cup.
  coffee::steps(app, 100);
  if (!crui::write_png(display.screen(), "coffee_5_enjoy.png")) return 3;
  coffee::steps(app, 1000);
  return coffee::current.get() == coffee::screen::drinks ? 0 : 12;
}
