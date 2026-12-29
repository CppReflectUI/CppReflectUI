// Step 3 of the coffee machine tutorial (docs/tutorial.md): pages. The screen
// of the drinks and the screen of the cup are pages of one state; NEXT and BACK change it, and so
// does a swipe, left to go on and right to go back. The new page slides in from the side it comes
// from.
//
//   coffee_3    writes coffee_3.png: the page of the cup half way in, then swipes back and on

#include "design.hpp"

#include <crui/image.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/png.hpp>
#include <crui/pointer.hpp>
#include <crui/shown.hpp>

#include <mp-units/systems/si.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace coffee {

using namespace crui::units;
using namespace mp_units::si::unit_symbols;

//! [fonts]
// The fonts of the typography tokens, as styles to merge. The compiler draws each font from the
// machine's typeface in a file of its own (font_text_*.cpp), and this file names it.
constexpr auto title_text =
  crui::style({.text_font = crui::font_of<"text.title">}) | tok.text.title;
constexpr auto label_text =
  crui::style({.text_font = crui::font_of<"text.label">}) | tok.text.label;
constexpr auto price_text    = crui::style({.text_font = crui::font_of<"text.price">});
constexpr auto caption_text  = crui::style({.text_font = crui::font_of<"text.caption">});
constexpr auto currency_text = crui::style({.text_font = crui::font_of<"text.currency">});
constexpr auto note_text     = crui::style({.text_font = crui::font_of<"text.note">});
constexpr auto sign_text     = crui::style({.text_font = crui::font_of<"text.sign">});
constexpr auto numeral_text  = crui::style({.text_font = crui::font_of<"text.numeral">});
constexpr auto body_text     = crui::style({.text_font = crui::font_of<"text.body">});
constexpr auto overline_text =
  crui::style({.text_font = crui::font_of<"text.overline">}) | tok.text.overline;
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
enum class screen { drinks, your_cup };

constinit crui::state<screen> current{screen::drinks};

template <screen To>
void go() {
  current = To;
}
//! [screens]

//! [photos]
// A photo of each drink, cut out, at 1.5 x target: the compiler decodes it.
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

// What a tile shows of each drink, in the order of the enum.
constexpr decltype(crui::image_file<espresso_png>) photos[] = {
  crui::image_file<espresso_png>,
  crui::image_file<lungo_png>,
  crui::image_file<cappuccino_png>,
  crui::image_file<latte_png>,
};
constexpr const char* names[]  = {"ESPRESSO", "LUNGO", "CAPPUCCINO", "LATTE"};
constexpr const char* prices[] = {"2.20", "2.40", "3.10", "3.40"};

// The chosen drink's photo, name and price, for the summary.
constinit crui::computed photo{[](drink d) { return photos[std::to_underlying(d)]; }, chosen};
constinit crui::computed name{[](drink d) { return names[std::to_underlying(d)]; }, chosen};
constinit crui::computed price{[](drink d) { return prices[std::to_underlying(d)]; }, chosen};

// What the fields say of the values.
constexpr std::array strength_words{
  "1 of 5 · Mild", "2 of 5 · Light", "3 of 5 · Medium", "4 of 5 · Strong", "5 of 5 · Intense"
};
constexpr const char* size_ranges[] = {
  "20 to 60 mL", "80 to 150 mL", "140 to 240 mL", "180 to 300 mL"
};

constinit crui::computed strength_word{
  [](strength s) { return strength_words[static_cast<std::size_t>(s.value - mildest.value)]; }, bold
};
constinit crui::computed size_range{
  [](drink d) { return size_ranges[std::to_underlying(d)]; }, chosen
};
//! [photos]

//! [parts]
// The header: the title top left, and the step top right as dots and "n / 4".
constexpr auto dot(bool on) {
  return crui::group({.style = on ? crui::look<"dot dot-on"> : crui::look<"dot">});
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
      crui::label({.text = count, .style = crui::look<"step"> | caption_text})
    )
  );
}

// The footer: going back bottom left, going on bottom right.
constexpr auto back(const char* text, crui::tree_handler auto go_to) {
  return crui::button(
    {.style = crui::look<"ghost">, .on_clicked = go_to},
    crui::label({.text = text, .style = label_text})
  );
}

constexpr auto primary(const char* text, crui::tree_handler auto go_to) {
  return crui::button(
    {.style = crui::look<"primary">, .on_clicked = go_to},
    crui::label({.text = text, .style = label_text})
  );
}

constexpr auto primary(const char* text) {
  return crui::button(
    {.style = crui::look<"primary">}, crui::label({.text = text, .style = label_text})
  );
}

// A screen with nothing to go back to keeps the place empty.
constexpr auto no_back = crui::group({.size = {crui::size_content, crui::size_content}});

constexpr auto footer(crui::tree_node auto back, crui::tree_node auto next) {
  return crui::group({.id = "footer", .style = crui::look<"footer">}, back, next);
}
//! [parts]

//! [drinks]
// A tile: the photo, the name and the price. It is checked while its drink is the chosen one.
template <drink D>
constexpr auto tile() {
  return crui::button(
    {
      .checked    = crui::bind(picked<D>),
      .style      = crui::look<"tile">,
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
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &drinks_swiped},
  header("CHOOSE A DRINK", 1, "1 / 4"), tiles,
  footer(no_back, primary("NEXT", &go<screen::your_cup>))
);
//! [drinks]

//! [cup]
// A stepper: -, what is set, +. A button that can go no further is disabled.
constexpr auto stepper(
  const crui::dependency auto& at_least, const crui::dependency auto& at_most,
  crui::tree_handler auto less, crui::tree_handler auto more, crui::tree_node auto shown
) {
  return crui::group(
    {.style = crui::look<"stepper">},
    crui::button(
      {.disabled = crui::bind(at_least), .style = crui::look<"square">, .on_clicked = less},
      crui::label({.text = "-", .style = sign_text})
    ),
    shown,
    crui::button(
      {.disabled = crui::bind(at_most), .style = crui::look<"square">, .on_clicked = more},
      crui::label({.text = "+", .style = sign_text})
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
      crui::label({.text = text, .style = crui::look<"overline"> | overline_text}),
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
  return crui::group({.checked = crui::bind(segment_on<I>), .style = crui::look<"segment">});
}

constexpr auto segments = crui::group(
  {.style = crui::look<"segments">}, segment<1>(), segment<2>(), segment<3>(), segment<4>(),
  segment<5>()
);

constexpr auto size_value = crui::group(
  {.style = crui::look<"value">},
  crui::label({.text = crui::bind(cup, "{}"), .style = numeral_text}),
  crui::label({.text = "mL", .style = crui::look<"unit"> | body_text})
);

constexpr auto fields = crui::group(
  {.style = crui::look<"fields">},
  field("STRENGTH", strength_word, stepper(at_mildest, at_strongest, &milder, &stronger, segments)),
  field("SIZE", size_range, stepper(at_smallest, at_largest, &smaller, &larger, size_value))
);

// The summary of the cup: the chosen drink's photo, name, beans and price.
constexpr auto summary = crui::group(
  {.id = "summary", .style = crui::look<"summary">},
  crui::group(
    {.size = {100 * pct, crui::size_content}, .style = crui::look<"photo-box">},
    crui::image({.id = "summary-photo", .src = crui::bind(photo)})
  ),
  crui::label({.text = crui::bind(name), .style = crui::look<"summary-name"> | label_text}),
  crui::label(
    {.text = crui::bind(beans, "{} g of beans"), .style = crui::look<"beans"> | caption_text}
  ),
  crui::group({.style = crui::look<"spacer">}),
  crui::group(
    {.clickable = false,
     .size      = {crui::size_content, crui::size_content},
     .style     = crui::look<"price-row">},
    crui::label({.text = crui::bind(price), .style = numeral_text}),
    crui::label({.text = "€", .style = crui::look<"unit"> | body_text})
  )
);

//! [swipe]
// A swipe right does what BACK does.
void cup_swiped(crui::swipe way) {
  if (way == crui::swipe::right) go<screen::drinks>();
}
//! [swipe]

constexpr auto your_cup = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &cup_swiped},
  header("YOUR CUP", 2, "2 / 4"), crui::group({.style = crui::look<"cup">}, fields, summary),
  footer(back("BACK", &go<screen::drinks>), primary("BREW"))
);
//! [cup]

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
    crui::is<screen::drinks>(drinks), crui::is<screen::your_cup>(your_cup)
  )
);
//! [pages]

// The display's memory: the screen of the token file, size.screen-width x size.screen-height.
constinit crui::frame<tok.size.screen_width->raw(), tok.size.screen_height->raw()> frame;

// Moves the clock on by 10 ms and draws, `count` times.
void steps(crui::application& app, int count) {
  for (int i = 0; i < count; ++i) app.advance(10 * crui::ms), app.step();
}

// A swipe: the finger goes down at `from`, moves sideways a quarter of a target in each of six
// reads of LVGL (one and a half targets, past LVGL's 50 px), left when `way` is negative, and lifts.
constexpr int swipe_reads = 6;
constexpr int swipe_step  = tok.size.target->raw() / 4;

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

// Where the tokens put the middle of the header, and the middle of the second tile of the first
// row: the content between the header and the footer holds two rows, with a gap between them and
// one below.
constexpr auto margin        = tok.layout.margin->raw();
constexpr auto gap           = tok.layout.gap->raw();
constexpr auto header_height = tok.layout.header_height->raw();
constexpr auto content_height =
  tok.size.screen_height->raw() - header_height - tok.layout.footer_height->raw();
constexpr crui::point header_middle{width / 2, header_height / 2};
constexpr crui::point second_tile{
  width - margin - (width - 2 * margin - gap) / 4, header_height + (content_height - 2 * gap) / 4
};

// A swipe right on the cup goes back; a swipe left on the drinks goes on, also when it starts on a
// tile, and does not choose that tile.
int swipe_back_and_on(crui::application& app, crui::pointer<>& finger) {
  swipe(app, finger, header_middle, swipe_step);
  steps(app, 30);
  if (current.get() != screen::drinks) return 4;
  swipe(app, finger, second_tile, -swipe_step);
  steps(app, 30);
  if (current.get() != screen::your_cup) return 5;
  return chosen.get() == drink::espresso ? 0 : 6;
}

}  // namespace coffee

int main() {
  crui::application app;
  crui::display display{app, coffee::frame};
  auto root = crui::mount<coffee::ui>(display.screen());
  if (!root) return 1;
  crui::pointer finger{display};
  coffee::steps(app, 5);  // past the first refresh
  const auto screen = display.screen();
  if (screen.get<"width">() != coffee::width) return 8;
  if (screen.get<"height">() != coffee::tok.size.screen_height->raw()) return 8;

  // The reader goes on to the cup: the page slides in, on a clock that steps 10 ms at a time.
  // Half way, the picture shows both pages.
  coffee::go<coffee::screen::your_cup>();
  coffee::steps(app, 10);
  if (!crui::write_png(display.screen(), "coffee_3.png")) return 3;

  // When the slide has ended, the swipes go back and on, and BACK goes back.
  coffee::steps(app, 30);
  if (const int wrong = coffee::swipe_back_and_on(app, finger)) return wrong;
  coffee::go<coffee::screen::drinks>();
  coffee::steps(app, 30);
  return coffee::current.get() == coffee::screen::drinks ? 0 : 2;
}
