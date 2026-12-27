// The parts of the rule that every text can be read (crui/detail/contrast.hpp), each with the values at its edges. It
// all runs in the compiler; tests/contrast.cpp asks the rule about whole trees.
#include <crui/crui.hpp>
#include <crui/theme.hpp>

#include <cstddef>
#include <meta>

namespace {

namespace rule = crui::detail::contrast;

using rule::black;
using rule::cascade;
using rule::paint;
using rule::problem;
using rule::scene;
using rule::solid;
using rule::sure;
using rule::unknown;
using rule::unset;
using rule::white;

// The parts take any int, and only `unset` and `unknown` mean something else.
constexpr int below = unknown - 1;
constexpr int red = 0xff0000, green = 0x00ff00, blue = 0x0000ff, grey = 0x808080, night = 0x202020;
constexpr int faintest = 0x010101;  // one step of each channel above black

// ---- what a style says -----------------------------------------------------------------------

consteval bool says(paint p) { return !p.empty(); }
static_assert(!says({}));
static_assert(says({.fade = 0}) && says({.fade = unknown}) && says({.shade = 0}) && says({.shade = unknown}));
static_assert(says({.layout = 0}) && says({.layout = unknown}) && says({.moved = 0}) && says({.moved = unknown}));

static_assert(!paint{}.colours());
static_assert(paint{.text_opa = 0}.colours() && paint{.text_opa = unknown}.colours());
static_assert(paint{.far = 0}.colours() && paint{.far = unknown}.colours());
static_assert(paint{.grad = 0}.colours() && paint{.grad = unknown}.colours());

static_assert(!paint{}.draws());
static_assert(paint{.ground = 0}.draws() && paint{.ground = unknown}.draws());
static_assert(paint{.opa = 0}.draws() && paint{.opa = unknown}.draws());
static_assert(paint{.image = 0}.draws() && paint{.image = unknown}.draws());

// A statement stays where the paint over it draws nothing, and goes where that draws a ground of its own.
consteval bool stated_under(const paint& over) {
  paint p{.stated = true};
  rule::lay_over(p, over);
  return p.stated;
}
static_assert(stated_under({.text = red}) && !stated_under({.opa = solid}));

constexpr auto ground_style = crui::text_ground(crui::raw(crui::rgb(night)));
constexpr const lv_style_t* ground_given = ground_style.layers.first->style;

// Only the selector of crui::contrast_unchecked skips the check; every other layer states a ground.
consteval bool skips(lv_style_selector_t selector) { return rule::statement_of({selector, ground_given}).skip; }
static_assert(skips(crui::detail::contrast_unchecked_selector));
static_assert(!skips(crui::detail::contrast_unchecked_selector - 1) && !skips(crui::detail::text_ground_selector));

// ---- the looks of a kind ---------------------------------------------------------------------

constexpr rule::state_paint alt_red{LV_STATE_ALT, {.text = red}};

static_assert(rule::kind_look{}.says_nothing());
static_assert(!rule::kind_look{.rest = {.text = red}}.says_nothing());
static_assert(!rule::kind_look{.first = &alt_red, .count = 1}.says_nothing());

// ---- states ----------------------------------------------------------------------------------

consteval std::size_t states_after(lv_style_selector_t selector, const paint& p) {
  cascade all;
  all.add(selector, p);
  return all.count;
}
static_assert(states_after(LV_STATE_PRESSED, {.text = red}) == 1);
static_assert(states_after(LV_STATE_PRESSED, {}) == 0);
static_assert(states_after(LV_STATE_DISABLED, {.text = red}) == 0);

// One state is one entry, and the entries are in LVGL's order.
consteval bool ranked() {
  cascade all;
  all.add(LV_STATE_PRESSED, {.text = red});
  all.add(LV_STATE_ALT, {.text = green});
  all.add(LV_STATE_PRESSED, {.ground = blue});
  return all.count == 2 && all.in[0]->state == LV_STATE_ALT && all.in[1]->state == LV_STATE_PRESSED &&
         all.in[1]->says.text == red && all.in[1]->says.ground == blue;
}
static_assert(ranked());

// A cascade starts with the states of the look, and knows each of them.
consteval unsigned known_from(const rule::kind_look& look) {
  cascade all;
  all.begin_with(look);
  return all.known();
}
static_assert(known_from({.first = &alt_red, .count = 1}) == LV_STATE_ALT);
static_assert(known_from({}) == 0);

// A look with fewer states than the cascade holds adds none.
consteval std::size_t begun_again() {
  cascade all;
  all.add(LV_STATE_PRESSED, {.text = red});
  all.add(LV_STATE_ALT, {.text = green});
  all.begin_with({.first = &alt_red, .count = 1});
  return all.count;
}
static_assert(begun_again() == 2);

// insert takes the place it is given, also one past the end.
consteval std::size_t inserted_past_the_end() {
  cascade all;
  all.insert(1, LV_STATE_PRESSED, {});
  all.count = 2;  // both places, so that the destructor frees the state
  return all.count;
}
static_assert(inserted_past_the_end() == 2);

// ---- themes ----------------------------------------------------------------------------------

constexpr crui::theme_styles one_button = crui::theme({.button = {.style = {.text_color = crui::raw(crui::rgb(red))}}});
constexpr crui::theme_styles one_indicator =
  crui::theme({.button = {.style = crui::on("indicator", {.text_color = crui::raw(crui::rgb(red))})}});

// The text that a theme's entries for one part of the widgets of its first entry's class give, or of another class.
consteval int themed(const crui::theme_styles& theme, unsigned part, bool other_class = false) {
  cascade out;
  const auto widgets = other_class ? std::meta::info{} : std::meta::reflect_constant(crui::detail::theme_access::first(theme)->widget);
  rule::add_theme(out, theme, part, widgets);
  return out.rest.text;
}
static_assert(themed(one_button, LV_PART_MAIN) == red);
static_assert(themed(one_button, LV_PART_MAIN, true) == unset);
static_assert(themed(one_button, LV_PART_INDICATOR) == unset);
static_assert(themed(one_indicator, LV_PART_INDICATOR) == red);
static_assert(themed(one_indicator, LV_PART_MAIN) == unset);

// LVGL's look of one part gives another part nothing.
static_assert(!rule::look_of_kind<"button", LV_PART_MAIN, crui::detail::lvgl_alone>.says_nothing());
static_assert(rule::look_of_kind<"button", LV_PART_INDICATOR, crui::detail::lvgl_alone>.says_nothing());

// A mode beyond the themes of the program is checked with the last of them.
using lvgl_only = rule::looks_of<crui::detail::theme_list<>>;
consteval int screen_ground(std::size_t mode) { return rule::look_in<"screen", LV_PART_MAIN, lvgl_only>(mode).rest.ground; }
static_assert(screen_ground(1) == screen_ground(0));

// ---- the scene -------------------------------------------------------------------------------

static_assert(rule::mix(white, black, solid) == white && rule::mix(white, black, solid + 1) == white);
static_assert(rule::mix(white, black, 0) == black);
static_assert(rule::mix(white, black, 1) == faintest);

static_assert(scene{.why = rule::picture, .is_beside = true}.reason() == rule::picture);
static_assert(scene{.is_beside = true}.reason() == rule::beside);

static_assert(scene{}.is_plain());
static_assert(!scene{.why = rule::picture}.is_plain() && !scene{.why_text = rule::bound_text}.is_plain());
static_assert(!scene{.text_opa = solid - 1}.is_plain() && !scene{.text_opa = solid + 1}.is_plain());
static_assert(!scene{.fade = solid - 1}.is_plain() && !scene{.fade = solid + 1}.is_plain());
static_assert(!scene{.shade = 1}.is_plain() && !scene{.shade = unset}.is_plain());  // only a shade of none
static_assert(!scene{.ground = black}.is_plain() && !scene{.far = black}.is_plain());

consteval scene with_text(const paint& p) {
  scene s;
  rule::enter_text(s, p);
  return s;
}
static_assert(with_text({.text = unknown}).why_text == rule::bound_text);
static_assert(with_text({.text_opa = unknown}).why_text == rule::bound_text);
static_assert(with_text({.text = below}).why_text == sure && with_text({.text_opa = below}).why_text == sure);

consteval scene with_effects(const paint& p, scene s = {}) {
  rule::enter_effects(s, p);
  return s;
}
static_assert(with_effects({.fade = unknown}).why == rule::faded);
static_assert(with_effects({.fade = below}).why == sure && with_effects({.fade = below}).fade == below);
static_assert(with_effects({.shade = unknown}).why == rule::tinted);
static_assert(with_effects({.shade = below}).why == sure && with_effects({.shade = below}).shade == below);
// Two shades mix into each other: each takes its share of what the other left.
constexpr int half = solid / 2;
static_assert(with_effects({.shade = half}, {.shade = half}).shade == solid - (solid - half) * (solid - half) / solid);

// The far end of a ground.
static_assert(rule::far_end({.far = red}, blue) == blue);
static_assert(rule::far_end({.far = red, .grad = LV_GRAD_DIR_NONE}, blue) == blue);
static_assert(rule::far_end({.far = red, .grad = LV_GRAD_DIR_VER}, blue) == red);
static_assert(rule::far_end({.grad = LV_GRAD_DIR_VER}, blue) == black);
static_assert(rule::far_end({.far = unknown, .grad = LV_GRAD_DIR_VER}, blue) == unknown);
static_assert(rule::far_end({.grad = unknown}, blue) == unknown);
static_assert(rule::far_end({.far = red, .grad = below}, blue) == red);

consteval scene on_ground(const paint& p, scene s = {}) {
  rule::enter_ground(s, p);
  return s;
}
static_assert(on_ground({.ground = red, .opa = unknown}).why == rule::bound_ground);
static_assert(on_ground({.ground = unknown, .opa = solid}).why == rule::bound_ground);
static_assert(on_ground({.ground = red, .opa = below}).why == sure);
static_assert(on_ground({.ground = below, .opa = solid}).ground == below);
static_assert(on_ground({.opa = solid}).ground == white);

// A ground that covers hides what lies beside it; a part of one does not.
static_assert(!on_ground({.ground = red, .opa = solid}, {.is_beside = true}).is_beside);
static_assert(!on_ground({.ground = red, .opa = solid + 1}, {.is_beside = true}).is_beside);
static_assert(on_ground({.ground = red, .opa = solid / 2}, {.is_beside = true}).is_beside);
// It hides the doubts about what lies under it, and keeps those about how it is drawn itself.
static_assert(on_ground({.ground = red, .opa = solid}, {.why = rule::picture | rule::tinted | rule::faded}).why ==
              (rule::tinted | rule::faded));

// The far end of the scene takes the far colour of a gradient, and the near one where that is not known.
constexpr paint to_green{.ground = red, .far = green, .opa = solid, .grad = LV_GRAD_DIR_VER};
static_assert(on_ground(to_green).ground == red && on_ground(to_green).far == green);
constexpr paint to_unknown{.ground = red, .far = unknown, .opa = solid, .grad = LV_GRAD_DIR_VER};
static_assert(on_ground(to_unknown).why == rule::gradient && on_ground(to_unknown).far == red);
constexpr paint to_below{.ground = red, .far = below, .opa = solid, .grad = LV_GRAD_DIR_VER};
static_assert(on_ground(to_below).why == sure && on_ground(to_below).far == below);

consteval scene entered(const paint& p) {
  scene s;
  rule::enter(s, p);
  return s;
}
static_assert(entered({.ground = red, .stated = true}).far == red);
static_assert(entered({.ground = red, .far = unknown, .stated = true}).far == unknown);
static_assert(entered({.ground = red, .far = green, .stated = true}).far == green);

// A ground with no opacity is not drawn; every other opacity is.
static_assert(entered({.ground = unknown, .opa = 0}).why == sure);
static_assert(entered({.ground = unknown, .opa = 1}).why == rule::bound_ground);
static_assert(entered({.ground = red, .opa = unknown}).why == rule::bound_ground);
// A picture that a style names (.bg_image_src) may lie under the text.
static_assert(entered({.image = unknown}).why == rule::picture);
static_assert(entered({.image = 0}).why == rule::picture);

// ---- contrast --------------------------------------------------------------------------------

constexpr double tolerance = 1e-6;
consteval bool about(double got, double want) { return got - want < tolerance && want - got < tolerance; }

// WCAG 2.2's curve: a channel up to 0.04045 of full is divided by 12.92, a brighter one follows a power. Of 255
// parts, the limit lies between 10 and 11.
constexpr double full_channel = 255, straight_slope = 12.92;
constexpr int dim = 5, last_straight = 10, first_curved = last_straight + 1;
constexpr double first_curved_light = 0.003346535763899161;  // ((11 / 255 + 0.055) / 1.055) to the power 2.4
static_assert(about(rule::linear(0), 0));
static_assert(about(rule::linear(dim), dim / full_channel / straight_slope));
static_assert(about(rule::linear(last_straight), last_straight / full_channel / straight_slope));
static_assert(about(rule::linear(first_curved), first_curved_light));
static_assert(about(rule::linear(solid), 1));

// A colour as bright as an end of the ground, or as one between, cannot be seen somewhere on it.
static_assert(rule::least_contrast(black, black, white) == 1);
static_assert(rule::least_contrast(grey, white, black) == 1);
static_assert(rule::least_contrast(grey, black, white) == 1);
static_assert(about(rule::least_contrast(black, grey, white), rule::ratio(rule::luminance(black), rule::luminance(grey))));
// The darkest point from red to green lies between them, and is looked for in steps of 15 parts of 255.
constexpr int darkest_part = 75;
static_assert(about(rule::least_contrast(black, red, green),
                    rule::ratio(rule::luminance(black), rule::luminance(rule::mix(green, red, darkest_part)))));

// ---- what is found ---------------------------------------------------------------------------

// Two problems are one when their colours, their reason and what they name agree.
constexpr char words[] = "ab";
consteval problem found(int text = 1, int ground = 1, unsigned why = 1, const char* what = "b", const char* said = words + 1) {
  return {text, ground, white, 1.0, why, 0, "who", what, said, false, 0};
}
consteval bool same_as_found(const problem& other) { return found().is_seen_as(other); }
static_assert(same_as_found(found()));
static_assert(!same_as_found(found(0)) && !same_as_found(found(2)));
static_assert(!same_as_found(found(1, 0)) && !same_as_found(found(1, 2)));
static_assert(!same_as_found(found(1, 1, 0)) && !same_as_found(found(1, 1, 2)));
static_assert(!same_as_found(found(1, 1, 1, "a")) && !same_as_found(found(1, 1, 1, "c")));
static_assert(!same_as_found(found(1, 1, 1, "b", words)) && !same_as_found(found(1, 1, 1, "b", words + 2)));

// One character of U+E000 to U+F8FF.
static_assert(rule::is_icon("\xee\x80\x80") && rule::is_icon("\xee\xb0\x80") && rule::is_icon("\xef\xa3\xbf"));
static_assert(!rule::is_icon("\xef\xa4\x80") && !rule::is_icon("\xe2\x82\xac") && !rule::is_icon("\xf0\x90\x90"));
static_assert(!rule::is_icon("\xee\x80\x80x") && !rule::is_icon("A") && !rule::is_icon(""));

}  // namespace
