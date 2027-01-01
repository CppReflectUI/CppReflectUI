// Every public name of CppReflectUI, used once. Two compilers read this file: GCC with the
// real headers, as part of the build, and Clang with the editor stubs of
// tools/editor/stubs (the test editor_api_uses). A name that the stubs lack, or
// declare with another shape, fails the second one.
//
// When you add a public name to include/crui, use it here and declare it in the stubs.
// tools/editor/inventory.py fails until both are done.

#include <crui/color_rule.hpp>
#include <crui/encoded_image.hpp>
#include <crui/painted.hpp>
#include <crui/collage.hpp>
#include <crui/pixels.hpp>
#include <crui/encoder.hpp>
#include <crui/font.hpp>
#include <crui/gesture.hpp>
#include <crui/icons.hpp>
#include <crui/host.hpp>
#include <crui/image.hpp>
#include <crui/list.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/mcp.hpp>
#include <crui/mode_look.hpp>
#include <crui/one_of.hpp>
#include <crui/png.hpp>
#include <crui/pointer.hpp>
#include <crui/repeat.hpp>
#include <crui/resolver.hpp>
#include <crui/runtime.hpp>
#include <crui/features.hpp>
#include <crui/features_json.hpp>
#include <crui/scenario.hpp>
#include <crui/scenario_host.hpp>
#include <crui/scaled_font.hpp>
#include <crui/shown.hpp>
#include <crui/keep.hpp>
#include <crui/navigator.hpp>
#include <crui/screen_rest.hpp>
#include <crui/signal.hpp>
#include <crui/signal_lamps.hpp>
#include <crui/signal_gesture.hpp>
#include <crui/signal_motion.hpp>
#include <crui/signal_type.hpp>
#include <crui/theme.hpp>
#include <crui/touch.hpp>
#include <crui/ui_scheduler.hpp>

#include <mp-units/systems/si.h>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace api_uses {

using namespace crui::units;
using mp_units::si::unit_symbols::h;
using mp_units::si::unit_symbols::km;
using mp_units::si::unit_symbols::min;

// ---- settings ---------------------------------------------------------------------

constexpr crui::config settings = crui::cfg<crui::override>;
static_assert(settings.allow.allocation && settings.allow.threads && settings.allow.files &&
              settings.allow.floating_point);
static_assert(!settings.rules.raw_style_values && !settings.rules.raw_integer_state);
static_assert(settings.limits.compile_time_image.value == 128 * 128);
static_assert(crui::settings_file<crui::override>.size == 0);
constexpr crui::allow_settings no_threads{.threads = false};
constexpr crui::rule_settings plain_styles{.raw_style_values = true};
constexpr crui::limit_settings small_pictures{.compile_time_image = crui::pixel_count{64 * 64}};
constexpr crui::hardware_settings a_cached_chip{.data_cache = crui::byte_count{64 * 1024}};
constexpr crui::byte_count stack{4096};
constexpr crui::settings_unit kib = crui::byte_count::units[1];
static_assert(!no_threads.threads && plain_styles.raw_style_values && stack.value == 4096 && kib.factor == 1024);
static_assert(small_pictures.compile_time_image.value == 64 * 64);
// Clang reads no annotation, so the description of a setting is used as a value here.
constexpr crui::described setting_text{"A setting of a project."};
static_assert(setting_text.text[0] == 'A');
constexpr char settings_doc[] = "{}";
constexpr crui::settings_text settings_doc_text{settings_doc, sizeof settings_doc - 1, "cppreflectui.json"};
static_assert(settings_doc_text.size == 2);

// ---- units ------------------------------------------------------------------------

constexpr crui::length wide = 320 * px;
constexpr crui::percent half = 50 * pct;
constexpr crui::length half_wide = half;
constexpr crui::angle quarter = 90 * deg;
constexpr crui::decidegrees fine = 22.5 * deg;
constexpr crui::decidegrees also_fine = quarter;
constexpr crui::duration soon = 300 * ms;
constexpr crui::duration later = 2 * sec;
constexpr crui::opa faint = 50 * pct;
constexpr crui::horizontal across = wide;
constexpr crui::vertical down = crui::size_content;
constexpr crui::along<crui::x_axis> also_across = across;
constexpr crui::along<crui::y_axis> also_down = down;
constexpr auto blue = crui::rgb(0x3366ff);
static_assert(wide.raw() == 320 && half.value == 50 && quarter.degrees == 90 && fine.tenths == 225);
static_assert(soon.ms == 300 && later.raw() == 2000 && fine == crui::decidegrees::from_number(22.5));
static_assert(crui::opa::cover.raw() == 255 && crui::opa::transparent.raw() == 0 && faint == crui::opa::from_raw(127));
static_assert(crui::length::px(3) == 3 * px && crui::length::content() == crui::size_content && also_fine == quarter);
static_assert(across.get() == wide && also_across.raw() == 320 && down == also_down && half_wide.raw() != 0);
static_assert(blue.blue == 0xff);
static_assert(std::same_as<decltype(crui::px), const crui::px_unit> && std::same_as<decltype(crui::pct), const crui::pct_unit>);
static_assert(std::same_as<decltype(crui::deg), const crui::deg_unit> && std::same_as<decltype(crui::ms), const crui::ms_unit>);
static_assert(std::same_as<decltype(crui::sec), const crui::sec_unit>);

constexpr crui::counter three = [] {
  crui::counter c{};
  ++c, ++c, --c;
  c += 3;
  c -= 1;
  return c;
}();
static_assert(three.value == 3 && three > crui::counter{2});

// ---- tokens and their types -------------------------------------------------------

constexpr char tokens_json[] = {
#embed "tokens.json"
    , 0};
constexpr auto tok = crui::tokens<tokens_json>;
// The same file read over Signal's day file: an alias may name a token of either.
constexpr auto tok_over = crui::tokens_over<tokens_json, crui::signal::day_document>;
static_assert(std::same_as<decltype(tok_over.space.gap), crui::token<crui::length>>);
static_assert(sizeof crui::signal::dark_document > 0);

// A resolver document read by the compiler, with the files it names by their paths.
constexpr char signal_over_json[] = {
#embed "signal_over.json"
    , 0};
constexpr char signal_over_resolver[] = {
#embed "signal_over.resolver.json"
    , 0};
constexpr crui::token_files resolver_files{crui::token_file<"signal_over.json", signal_over_json>, crui::signal::day_file,
                                         crui::signal::dark_file};
constexpr auto tok_resolved = crui::resolved_tokens<signal_over_resolver, resolver_files, {.mode = "dark"}>;
static_assert(std::same_as<decltype(tok_resolved.tile.bg_color), crui::token<lv_color_t>>);  // C API
static_assert(std::same_as<decltype(crui::signal::day_file), const crui::token_file_entry>);
static_assert(crui::most_token_files >= 3);

static_assert(std::same_as<decltype(tok.color.ink), crui::token<lv_color_t>>);  // C API
static_assert(std::same_as<decltype(tok.color.accent), crui::token<lv_color_t>>);  // C API
static_assert(std::same_as<decltype(tok.space.gap), crui::token<crui::length>>);
static_assert(std::same_as<decltype(tok.space._2xl), crui::token<crui::length>>);
static_assert(std::same_as<decltype(tok.opacity.half), crui::token<double>>);
static_assert(std::same_as<decltype(tok.time.quick), crui::token<crui::duration>>);
static_assert(std::same_as<decltype(tok.motion.fall), crui::token<crui::bezier>>);
static_assert(std::same_as<decltype(tok.font.text), crui::token<std::string_view>>);
static_assert(std::same_as<decltype(tok.text.label), crui::token<crui::typography_token>>);
static_assert(std::same_as<decltype(tok.card.border), crui::token<crui::border_token>>);
static_assert(std::same_as<decltype(tok.card.shadow), crui::token<crui::shadow_token>>);
static_assert(std::same_as<decltype(tok.card.fade), crui::token<crui::transition_token>>);

constexpr crui::bezier line{};
constexpr crui::shadow_token no_shadow{};
constexpr crui::border_token no_border{};
constexpr crui::typography_token no_type{};
constexpr crui::transition_token no_transition{};
constexpr crui::gradient_token no_gradient{};
constexpr crui::gradient_stop no_stop{};
constexpr crui::rgba_color no_alpha{};
static_assert(no_alpha.alpha == 255);
static_assert(line.x2 == 1 && no_shadow.blur == crui::length{} && no_border.width == crui::length{});
static_assert(no_type.font_weight == 400 && no_transition.delay == crui::duration{} && no_gradient.count == 0);
static_assert(no_stop.position == 0);

constexpr crui::length gap = tok.space.gap;
constexpr auto raw_gap = crui::raw(3 * px);
static_assert(std::same_as<decltype(raw_gap), const crui::raw_value<crui::length>>);
static_assert(gap == *tok.space.gap && raw_gap.value == 3 * px);

// A stub token holds the value of a length, a time and a number, so code that needs a token's
// value while it compiles, such as the size of a frame, reads in the editor as it builds.
static_assert(tok.space.gap->raw() == 8 && tok.space._2xl->raw() == 32);
static_assert(tok.time.quick->raw() == 150 && *tok.opacity.half == 0.5);
static_assert(crui::frame<tok.space._2xl->raw(), tok.space.gap->raw()>::width == 32);
static_assert(std::same_as<decltype(crui::signal::dark_tokens.color.muted), crui::token<lv_color_t>>);  // C API
static_assert(std::same_as<decltype(crui::signal::day_tokens.color.ground), crui::token<lv_color_t>>);  // C API

// ---- Signal's typefaces -----------------------------------------------------------

constexpr auto signal_title = crui::signal::type(crui::signal::type_tokens.text.title);
constexpr auto signal_reading = crui::signal::numerals(crui::signal::type_tokens.text.numeral_l);
constexpr crui::typeface own_barlow{{"Barlow", 500, crui::signal::barlow_medium_ttf},
                                  {"Barlow Condensed", 600, crui::signal::barlow_condensed_semibold_ttf},
                                  {"Barlow Condensed", 700, crui::signal::barlow_condensed_bold_ttf}};
constexpr auto signal_fonts = std::pair{crui::signal::body_font, crui::signal::label_font};
constexpr crui::length signal_spacing = crui::signal::label_spacing;
static_assert(std::same_as<decltype(crui::signal::lamps.dark.green), crui::token<lv_color_t>>);  // C API
static_assert(std::same_as<decltype(crui::signal::lamps.day.blue), crui::token<lv_color_t>>);  // C API
static_assert(std::same_as<decltype(crui::signal::motion.duration.settle), crui::token<crui::duration>>);
static_assert(std::same_as<decltype(crui::signal::motion.ease.back), crui::token<crui::bezier>>);

// ---- styles and themes ------------------------------------------------------------

constexpr auto card = crui::style({.bg_color = tok.color.ink,
                                 .bg_grad_dir = "ver",
                                 .bg_opa = tok.opacity.half,
                                 .pad_all = tok.space.gap,
                                 .radius = crui::raw(3 * px)}) |
                      tok.card.border | tok.card.shadow | tok.card.fade | tok.text.label;
constexpr auto loud = card | crui::style({.bg_color = tok.color.accent});
constexpr auto knob = loud | crui::on("knob", "pressed", {.bg_color = tok.color.ink}) |
                      crui::on("checked", {.bg_opa = tok.opacity.half});

constexpr crui::theme_styles look = crui::theme({
    .button = {.style = card, .style_pressed = {.bg_color = tok.color.accent}},
    .obj = {.style = {.pad_gap = tok.space.gap}},
    .screen = {.style = {.bg_color = tok.color.ink}},
    .slider = {.style = knob},
    .toggle = {.style_indicator = {.bg_opa = tok.opacity.half}},
});
static_assert(!look.empty() && crui::theme_styles{}.empty());

// What a text lies on, and why one is not checked.
constexpr auto on_scrim = card | crui::text_ground(tok.color.ink);
constexpr auto on_photo = crui::text_ground(tok.color.ink, tok.color.accent) | crui::text_ground(crui::raw(crui::rgb(0x000000)));
constexpr auto on_video = card | crui::contrast_unchecked<"the user picks the video">;
constexpr auto small_key = card | crui::touch_unchecked<"sixteen keys share a small face">;
constexpr auto drawn_by_the_device = card | crui::font_holds("0123456789") | crui::glyphs_unchecked<"the file holds every letter of Europe">;
static_assert(crui::touch_target<> == crui::length::px(48));
constexpr auto no_themes = crui::display_themes<crui::override>;

// ---- fonts and pictures -----------------------------------------------------------

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr unsigned char picture_png[] = {
#embed "dot.png"
};

constexpr auto type = crui::typeface({{"Barlow", 500, barlow_ttf}});
constexpr auto label_font = type(tok.text.label);
constexpr auto odd_font = crui::font<barlow_ttf>(12 * px, "0123456789 km/h");
constexpr auto priced_font = crui::font<barlow_ttf>(12 * px, crui::ascii_plus<"€·">);
constexpr auto sized_digits = crui::font<barlow_ttf>.sizes(12 * px, 16 * px, "0123456789");
constinit crui::state digit_size{12 * px};
extern const crui::sized_font shared_digits;  // drawn in another file
constexpr auto shared_style = crui::style({.text_font = crui::bind(shared_digits, digit_size)});
constexpr auto sized_style = crui::style({.text_font = crui::bind(sized_digits, digit_size)});
constexpr std::string_view latin_text = crui::latin1_plus<"€">;
constexpr std::string_view all_latin1 = crui::latin1;  // the set turns into its text
static_assert(std::same_as<decltype(latin_text), const std::string_view>);  // C API
constexpr crui::face_file face{"Barlow", 500, barlow_ttf};
static_assert(std::same_as<decltype(label_font), const crui::token<const lv_font_t*>>);  // C API
static_assert(std::same_as<decltype(odd_font), const lv_font_t* const>);  // C API
static_assert(std::same_as<decltype(priced_font), const lv_font_t* const>);  // C API

// crui::like and crui::name_of in a property: the editor reads each as a value of the property's type.
enum class roast { light, dark };
struct roast_names {
  static constexpr char light[] = "Light";
  static constexpr char dark[]  = "Dark";
};
struct roast_pictures {
  static constexpr auto light = crui::image_file<picture_png>;
  static constexpr auto dark  = crui::image_file<picture_png>;
};
template <roast R>
constexpr auto roast_tile() {
  return crui::button(crui::image({.src = crui::like<R, roast_pictures>}),
                    crui::label({.text = crui::like<R, roast_names>}), crui::label({.text = crui::name_of<R>}));
}
constexpr auto roast_tiles = crui::row(roast_tile<roast::light>(), roast_tile<roast::dark>());
static_assert(face.weight == 500 && face.family == "Barlow" && face.characters.empty());

constinit crui::scaled_font reading{barlow_ttf, tok.text.label};
constinit crui::scaled_font other_reading{barlow_ttf, crui::raw(20 * px)};

constexpr auto gear_text = crui::glyph<"gear">;
constexpr auto icon_list = crui::glyphs<"gear", "plus">;
constexpr auto gear_icon = crui::icon<"gear">({.id = "gear"});
static_assert(std::same_as<decltype(gear_text), const char* const>);

constexpr auto dot = crui::image_file<picture_png>;
constexpr auto kept_dot = crui::encoded_image<picture_png>;
constexpr auto dot_mask = crui::mask_file<picture_png>;
constexpr auto dark_dot = crui::image_file<picture_png, crui::lightness_inverted>;
constexpr crui::color_rule chosen_rule(bool dark) { return dark ? crui::lightness_inverted : crui::color_kept; }

constinit crui::pixel_room<8, 4> chart_room;
constinit crui::pixels chart{chart_room};
constexpr auto chart_image = crui::image({.id = "chart", .src = crui::bind(chart)});
static_assert(std::same_as<decltype(chart), crui::pixels<8, 4>> && chart.width() == 8 && chart.height() == 4);

void write_the_chart(std::span<const std::uint8_t> palette, std::span<const std::uint8_t> pixels, bool dark) {
  crui::pixel_writer writer{chosen_rule(dark)};
  writer.palette(palette.first(3 * crui::pixel_writer::most_colors));
  writer.put_indexed(chart.row(0), pixels);
  writer.put_rgb(chart.row(1), pixels);
  writer.put_rgba(chart.row(2), pixels);
  chart.changed();
}

constinit crui::state<crui::angle> chart_turn{crui::angle{0}};
void paint_the_chart(crui::painted_line& piece, crui::angle turn) {
  if (piece.y() == 0) piece.fill(crui::rgb(0x000000));
  if (piece.left() == 0 && piece.right() > 0 && piece.y() < piece.height() && piece.width() > 0) piece.put(0, crui::rgb(0xffffff));
  crui::copy_turned(piece, chart, {.at = {4, 2}, .pivot = {4, 2}, .scale = crui::scale{512}, .turn = turn});
}
constexpr auto painted_chart = crui::group(crui::painted(&paint_the_chart, chart_turn));
constinit crui::collage_pictures<2> collage_of_charts;
constinit crui::state collage_zoom{crui::scale{256}};
constinit crui::state collage_turn{crui::decidegrees{0}};
constinit crui::state collage_pan{0 * px};
constexpr auto collage_tree = crui::group(crui::collage(
  {.scale = crui::bind(collage_zoom), .turn = crui::bind(collage_turn), .x = crui::bind(collage_pan), .y = crui::bind(collage_pan)},
  collage_of_charts));
constinit crui::collage_line<2> collage_way;
constexpr auto lined_collage = crui::group(crui::collage({.scale = crui::bind(collage_zoom)}, collage_of_charts, collage_way));
constinit crui::state collage_lost{false};
constexpr auto collage_of_images = crui::group(crui::collage(
  {.scale = crui::bind(collage_zoom)},
  crui::image({.inner_align = "tile", .src = crui::bind(chart)}),
  crui::image({.hidden = crui::bind(collage_lost), .src = crui::bind(chart), .x = crui::bind(collage_pan), .y = -4 * px})));
constexpr crui::collage_options collage_at_rest{};
inline void lay_the_collage() {
  collage_of_charts.put(0, chart, {0, 0});
  collage_of_charts.put_repeated(1, chart, {-4, -2});
  collage_of_charts.hide(1);
  collage_of_charts.changed();
  collage_way.draw_as({.color = crui::rgb(0x1f3fbf), .width = 8 * px, .edge_color = crui::rgb(0xffffff), .edge_width = 2 * px});
  constexpr crui::collage_stroke thin{.color = crui::rgb(0x000000), .width = 1 * px};
  collage_way.draw_as(thin);
  static_assert(std::same_as<decltype(collage_way.put(std::array<crui::point, 2>{{{0, 0}, {4, 4}}})), bool>);
  collage_way.place({2, 2}, crui::scale{128});
  collage_way.hide();
}
constexpr crui::placement where_it_lies{};
static_assert(where_it_lies.scale == crui::scale{256});
inline void draw_the_chart() {
  chart.fill(crui::rgb(0x102030));
  chart.put(1, 2, crui::rgb(0xff8000));
  chart.row(0)[0] = chart.rows()[chart.stride()];
  chart.changed();
}
static_assert(chart.pixel_bytes() >= 2);
static_assert(std::same_as<decltype(dot), const lv_image_dsc_t* const>);  // C API
static_assert(std::same_as<decltype(kept_dot), const lv_image_dsc_t* const>);  // C API
static_assert(std::same_as<decltype(dot_mask), const lv_image_dsc_t* const>);  // C API

// ---- state ------------------------------------------------------------------------

using speed_t = decltype(0 * km / h);
enum class mode { off, eco, sport };
struct tab_index {
  int value;
};

constinit crui::state speed{0 * km / h};
constinit crui::state limit{50 * km / h};
constinit crui::state clicks{crui::counter{}};
constinit crui::state<mode> current_mode{mode::off};
constinit crui::state shown{true};
constinit crui::state tab{tab_index{0}};
constinit crui::state indent{8 * px};  // a length: a position or a size follows it
constinit crui::state dimmed{crui::percent{60}};
constinit crui::computed over_limit{[](speed_t s, speed_t l) { return s > l; }, speed, limit};
constinit crui::computed gap_to_limit{[](speed_t s, speed_t l) { return l - s; }, speed, limit};
constinit crui::effect log{[](speed_t) {}, speed};

static_assert(std::same_as<decltype(over_limit)::value_type, bool>);
static_assert(std::same_as<decltype(speed.get()), speed_t>);
static_assert(std::same_as<decltype(crui::bind(speed)), crui::binding<speed_t>>);
static_assert(std::same_as<decltype(crui::bind(clicks, "{} clicks")), crui::formatted_binding<crui::counter>>);
static_assert(std::same_as<decltype(crui::bind(over_limit)), crui::binding<bool>>);
static_assert(std::same_as<decltype(crui::bind(gap_to_limit, "{} left")), crui::formatted_binding<speed_t>>);
static_assert(std::same_as<decltype(crui::bind(reading)), crui::font_binding>);
static_assert(std::same_as<decltype(crui::bind(indent)), crui::binding<crui::length>>);
static_assert(crui::state_value<crui::length>);

void reset() { speed = 0 * km / h; }
void seen(crui::event e) { static_cast<void>(e.code()), static_cast<void>(e.raw()), static_cast<void>(e.target<crui::obj>()); }

void use_state() {
  speed = 120 * km / h;
  speed.set(2 * km / min);
  speed += 10 * km / h;
  speed -= 10 * km / h;
  ++clicks;
  --clicks;
  clicks.update([](crui::counter c) { return ++c; });
  static_cast<void>(speed.number());
  static_cast<void>(clicks.number());
  static_cast<void>(tab.get().value);
  static_cast<void>(shown.raw());
  static_cast<void>(shown.observe([](bool) {}));
  shown.reset();
  static_cast<void>(over_limit.get());
  static_cast<void>(over_limit.raw());
  over_limit.reset();
  static_cast<void>(log.start());
  log.reset();
  reading.resize(tok.text.label);
  reading.resize(crui::raw(31 * px));
  static_cast<void>(reading.size());
  static_cast<void>(reading.raw());
  reading.reset();
  other_reading.reset();
}

// ---- option lists -----------------------------------------------------------------

enum class quality { best, medium, draft };
constinit crui::state<quality> chosen_quality{quality::medium};
static_assert(std::same_as<decltype(crui::options_of<quality>), const crui::option_list>);
static_assert(std::same_as<decltype(crui::options_of<quality, crui::but<quality::draft>>), const crui::option_list>);
static_assert(std::is_empty_v<crui::but<quality::draft>>);
static_assert(std::convertible_to<const char*, crui::option_list>);
static_assert(requires { crui::option_text<quality>::of(quality::best); });

// ---- the tree ---------------------------------------------------------------------

constexpr auto ui = crui::column({.flex_align = {"center", "center", "start"}, .size = {320 * px, 240 * px}})[
    crui::label({.id = "title", .text = "Speed", .style = {.text_font = label_font}}),
    crui::label({.text = crui::bind(speed), .style = {.text_font = crui::raw(odd_font)}}),
    crui::label({.text = "Aside", .x = crui::bind(indent), .style = crui::style({.opa = crui::bind(dimmed)}) | crui::contrast_unchecked<"it fades on purpose">}),
    crui::label({.text = crui::bind(clicks, "{} clicks"), .style = crui::style({.text_font = crui::bind(reading)}) | crui::font_holds("0123456789 clicks")}),
    crui::arc({.id = "speedo", .range = {0, 240}, .rotation = 90 * deg, .value = crui::bind(speed)}),
    crui::bar({.id = "level", .value = {10, false}, .width = 50 * pct}),
    crui::slider({.id = "volume", .ext_click_area = 24, .value = {3, false}, .style_knob = card}),
    crui::toggle({.id = "power", .checked = true, .ext_click_area = 24}),
    crui::checkbox({.id = "agree", .ext_click_area = 24, .text = "Yes"}),
    crui::image({.id = "picture", .align = "center", .rotation = 22.5 * deg, .src = dot}),
    crui::image({.src = kept_dot}),
    crui::textarea({.id = "note", .ext_click_area = 24, .one_line = true}),
    crui::dropdown({.id = "choice", .ext_click_area = 24, .options = "a\nb"}),
    crui::dropdown({.id = "sizes", .ext_click_area = 24, .options = {"100%", "75%", "50%"}}),
    crui::dropdown({.id = "grade", .ext_click_area = 24, .options = crui::options_of<quality, crui::but<quality::draft>>,
                  .selected = crui::bind(chosen_quality)}),
    crui::roller({.id = "wheel", .ext_click_area = 24, .options = {{"Mon", "Tue", "Wed"}, "infinite"}}),
    crui::spinner({.id = "busy"}),
    crui::widget<"spinbox">({.id = "count", .ext_click_area = 24, .range = {0, 9}}),
    crui::row[crui::box({.id = "card", .hidden = crui::bind(over_limit), .style = loud})],
    crui::group[crui::button({.id = "reset", .ext_click_area = 24, .style_pressed = {.bg_color = tok.color.ink}, .on_clicked = &reset, .on_pressed = &seen})[
        crui::label({.text = "Reset"})]]];

static_assert(ui.id().empty());
static_assert(std::same_as<crui::obj, crui::view<"obj">>);
static_assert(crui::view<"arc">::kind == "arc");

constexpr crui::props<"arc"> arc_props{.value = 1};
constexpr crui::animatable<"arc"> arc_ends{.value = {0, 100}};
constexpr crui::from_to<crui::horizontal> widths{80 * px, 120 * px};
static_assert(widths.is_set() && widths.from() == crui::horizontal{80 * px} && widths.to() == crui::horizontal{120 * px});

// ---- what a props struct is made of -----------------------------------------------

constexpr crui::arg<crui::angle> turn{90 * deg};
constexpr crui::strict<std::int32_t> whole{3};
constexpr crui::strict<bool> truth{true};
constexpr crui::nonnegative<crui::angle> sweep{270 * deg};
constexpr crui::handler on_reset{&reset};
constexpr crui::styled<crui::length> from_token{tok.space.gap};
constexpr crui::styled<crui::length> not_from_token{crui::raw(3 * px)};
constexpr crui::text_format in_kmh{"{} km/h"};
static_assert(whole.raw() == 3 && truth.raw());
static_assert(sweep.get() == 270 * deg);
static_assert(std::same_as<decltype(crui::label()), crui::node<"label">>);
static_assert(std::same_as<decltype(crui::view<"button">{}.next().clicked), crui::event_ref<LV_EVENT_CLICKED>>);  // C API
static_assert(std::same_as<decltype(crui::mount<ui>(crui::obj{})), crui::mounted<ui>>);
static_assert(crui::storage_size<ui> == sizeof(crui::mounted<ui>));

// ---- an application, a display, a mounted tree ------------------------------------

// A window as a platform makes one: it joins the loop, shows the frame, feeds a pointer.
struct editor_window {
  crui::in_loop<editor_window> loop;
  explicit editor_window(crui::application& app) : loop{app, *this} {}
  void poll() {}
  void wait(crui::duration) {}
  void operator()(crui::area) {}
  void attach(crui::display&) {}
  void detach(crui::display&) {}
  void attach(crui::pointer_feed) {}
  void detach(crui::pointer_feed) {}
  void attach(crui::encoder_feed) {}
  void detach(crui::encoder_feed) {}
  void attach(crui::touch_feed) {}
  void detach(crui::touch_feed) {}
  void hide() {}
  void show() {}
};

constinit crui::mounted<ui> page;
constexpr auto popup = crui::column[crui::label({.text = "Popup"})];
constinit crui::one_of<ui, popup> slot;

// crui::shown and crui::when: a page for the value of a state, a tree while a flag is true.
enum class screen_page { main, popup_page, none };
constinit crui::state<screen_page> current_page{screen_page::main};
constinit crui::state<bool> busy{false};
void on_popup(crui::held<popup> shown_popup) { static_cast<void>(shown_popup.has_value()); }
void popup_in_front(crui::held<popup> front_popup) { static_cast<void>(front_popup.has_value()); }
constexpr auto pager = crui::group[crui::shown(current_page)[
    crui::is<screen_page::main>(ui), crui::is<screen_page::popup_page>(popup, {.on_shown = &on_popup, .on_front = &popup_in_front}), crui::otherwise()]];
constexpr auto spinner_while_busy = crui::group[crui::when(busy)[popup]];
constexpr auto empty_arm = crui::is<screen_page::none>();
constinit const crui::page popup_page = crui::page_of<popup, {.on_shown = &on_popup, .on_front = &popup_in_front}>;
constinit const crui::page main_page = crui::page_of<ui>;
constexpr auto slide_in = crui::transition({.x = {320 * px, 0 * px}}, 200 * crui::ms);
constexpr auto slide_out = crui::transition({.x = {0 * px, 320 * px}}, 200 * crui::ms);
constexpr auto back_in = crui::transition({.x = {-320 * px, 0 * px}}, 200 * crui::ms);
constexpr auto back_out = crui::transition({.x = {0 * px, -320 * px}}, 200 * crui::ms);
constexpr auto two_ways_pages =
    crui::group[crui::shown(current_page, {.enter = slide_in, .leave = slide_out, .enter_back = back_in, .leave_back = back_out})[
        crui::is<screen_page::main>(main_page),
        crui::is<screen_page::popup_page>(popup_page, {.enter = back_in, .leave = back_out}), crui::otherwise()]];
constexpr auto sliding_pages = crui::group[crui::shown(current_page, {.alive = 2, .enter = slide_in, .leave = slide_out})[
    crui::is<screen_page::main>(main_page), crui::is<screen_page::popup_page>(popup_page), crui::otherwise()]];
static_assert(crui::page_of<popup>.size > 0);

// crui::keeper: settings that outlive the program.
struct kept_settings {
  crui::state_between<crui::counter, 0, 100> volume{crui::counter{40}};
  crui::state<bool> muted{false};
};
constinit kept_settings all_kept;
struct no_store {
  std::optional<std::int32_t> read(const char*) { return std::nullopt; }
  bool write(const char*, std::int32_t) { return true; }
};
static_assert(crui::kept_store<no_store> && !crui::kept_store<kept_settings>);
static_assert(crui::dependency<decltype(all_kept.volume)>);
static_assert(decltype(all_kept.volume)::may_be(100) && !decltype(all_kept.volume)::may_be(101));
constexpr auto kept_ui = crui::label({.hidden = crui::bind(all_kept.muted), .text = crui::bind(all_kept.volume, "{}")});
void keep_settings() {
  no_store store;
  crui::keeper keeps{store, all_kept};
  static_assert(std::same_as<decltype(keeps), crui::keeper<kept_settings>>);
  constexpr crui::keep_options rests_shortly{.rest = 500 * ms};
  crui::keeper keeps_soon{store, all_kept, rests_shortly};
  all_kept.volume = crui::counter{50};
  all_kept.volume.update([](crui::counter v) { return v; });
  static_cast<void>(keeps.save() && keeps_soon.save());
}

// crui::screen_rest: a screen that dims and goes off while nobody looks at it.
constinit crui::state<crui::rest_when> rests_when{crui::rest_when::away};
constinit crui::state<bool> a_torch{false};
constinit crui::screen_rest rest{{.when = rests_when, .lit_while = a_torch, .lit_for = 10 * crui::sec, .still_for = 60 * crui::sec,
                                   .off_after = 10 * crui::sec, .goes_off = true}};
constinit crui::screen_rest rests_as_it_comes;
static_assert(std::same_as<decltype(rest), crui::screen_rest<>>);
constinit crui::computed panel_share{
    [](crui::screen_light now) { return now == crui::screen_light::lit ? 100 * pct : now == crui::screen_light::dim ? 15 * pct : 0 * pct; },
    rest.level()};
void let_it_rest(crui::display& screen) {
  constexpr crui::rest_options only_dims{.when = crui::rest_when::away_or_still, .goes_off = false};
  crui::screen_rest dims{only_dims};
  rest.start(screen);
  rest.set_attention(crui::attention::away);
  rest.pretend(crui::attention::looked_at);
  rest.stop_pretending();
  rest.wake();
  rest.wake(5 * crui::sec);
  const crui::screen_hold lit = rest.hold();
  static_cast<void>(rest.started() && dims.level().get() == crui::screen_light::lit && rests_as_it_comes.started());
}

// crui::navigator: the screens with a history.
constinit crui::navigator nav{screen_page::main};
static_assert(std::same_as<decltype(nav), crui::navigator<screen_page>> && crui::dependency<crui::navigator<screen_page>>);
static_assert(std::same_as<decltype(nav.current()), screen_page>);
constinit crui::computed on_main{[](screen_page p) { return p == screen_page::main; }, nav};
void popup_left() {}
void open_popup() { nav.go(screen_page::popup_page); }
constexpr auto history_ui = crui::group(crui::shown(
    nav,
    {.alive = 2, .back = crui::swipe_from("bottom", 24 * px), .enter = slide_in, .leave = slide_out, .on_back_at_home = &open_popup},
    crui::is<screen_page::main>(ui), crui::is<screen_page::popup_page>(popup, {.on_left = &popup_left, .no_back_swipe = true}), crui::otherwise()));
constinit const crui::page popup_page_left = crui::page_of<popup, {.on_left = &popup_left}>;
void navigate() {
  nav.go(screen_page::popup_page);
  nav.replace(screen_page::popup_page);
  nav.close(screen_page::popup_page);
  nav.back();
  nav.home();
  static_cast<void>(nav.get() == screen_page::main && on_main.get());
}

// The same with the children as arguments: properties first, then each child.
constexpr auto pager_call = crui::group(crui::shown(
    current_page, crui::is<screen_page::main>(ui), crui::is<screen_page::popup_page>(popup), crui::otherwise()));
constexpr auto sliding_call = crui::group(crui::shown(
    current_page, {.alive = 2, .enter = slide_in, .leave = slide_out}, crui::is<screen_page::main>(ui),
    crui::otherwise()));
constexpr auto spinner_call = crui::group({.id = "spin"}, crui::when(busy, popup));
static_assert(std::same_as<decltype(crui::when(busy, popup)), decltype(crui::when(busy)[popup])>);
static_assert(std::same_as<decltype(crui::shown(current_page, crui::is<screen_page::main>(ui), crui::otherwise())),
                           decltype(crui::shown(current_page)[crui::is<screen_page::main>(ui), crui::otherwise()])>);
constexpr auto boxed = crui::column({.size = {100 * pct, crui::size_content}}, crui::label({.text = "a"}), crui::label());
constexpr auto boxed_bare = crui::row(crui::label({.text = "a"}), crui::button({.id = "go"}, crui::label({.text = "Go"})));
// The call form and the subscript form build the same node.
static_assert(std::same_as<std::remove_const_t<decltype(boxed)>, decltype(crui::column({.size = {100 * pct, crui::size_content}})[
                                              crui::label({.text = "a"}), crui::label()])>);
static_assert(std::same_as<std::remove_const_t<decltype(boxed_bare)>, decltype(crui::row[crui::label({.text = "a"}),
                                                                   crui::button({.id = "go"})[crui::label({.text = "Go"})]])>);

constinit crui::frame<320, 240> frame;
constinit crui::band<320, 240, 10> band;
static_assert(crui::frame<320, 240>::width == 320 && crui::frame<320, 240>::height == 240 && crui::frame<320, 240>::stride > 0);
static_assert(crui::band<320, 240, 10>::lines == 10 && crui::band<320, 240, 10>::width == 320 && crui::band<320, 240, 10>::height == 240);

void changed(crui::area) {}
void send(crui::area, std::span<const std::byte>) {}
struct frame_listener {
  void operator()(crui::area) {}
};
struct band_listener {
  void operator()(crui::area, std::span<const std::byte>) {}
};
static_assert(crui::frame_panel<frame_listener> && crui::band_panel<band_listener>);
struct picture_listener {
  void operator()(crui::area) {}
  void operator()(std::span<const crui::placed_picture> all) {
    for (const crui::placed_picture& one : all) static_cast<void>(one.pixels.size() + one.stride + static_cast<std::size_t>(one.where.width));
  }
};
static_assert(crui::picture_panel<picture_listener> && !crui::picture_panel<frame_listener>);
struct whole_frame_listener {
  void operator()(crui::area, std::span<const std::byte>) {}
  void operator()(crui::drawn_lines lines) {
    static_cast<void>(lines.frame.size() + lines.stride + static_cast<std::size_t>(lines.first + lines.count));
  }
};
static_assert(crui::whole_frame_panel<whole_frame_listener> && !crui::whole_frame_panel<band_listener>);
crui::kept_frames<320, 240> frame_room;
using small_screen = crui::band<320, 240, 24>;
static_assert(crui::screen_memory<small_screen> && crui::screen_memory<crui::frame<320, 240>> && !crui::screen_memory<int>);
static_assert(std::same_as<crui::kept_frames_for<small_screen>, crui::kept_frames<320, 240>>);
static_assert(std::same_as<crui::pictures_for<small_screen>, crui::pictures<320, 240, 2>>);
static_assert(std::same_as<crui::pictures_for<small_screen, 3>, crui::pictures<320, 240, 3>>);
static_assert(crui::kept_frames<320, 240>::width == 320 && crui::kept_frames<320, 240>::height == 240);
crui::pictures<320, 240, 2> picture_room;
// A room is memory that a program holds from its start, so it is written constinit, as the tests write it.
constinit crui::kept_frames_for<small_screen> frame_room_from_the_start;
constinit crui::pictures_for<small_screen> picture_room_from_the_start;
static_assert(crui::pictures<320, 240, 2>::count == 2 && crui::pictures<320, 240, 2>::width == 320 && crui::pictures<320, 240, 2>::height == 240);

crui::duration since_start() { return 0 * ms; }
void wait(crui::duration) {}

constinit crui::lvgl_heap program_heap;
static_assert(sizeof program_heap.bytes != 0);  // .heap = program_heap needs a build with the option

int use_application() {
  crui::application app{{.clock = &since_start, .idle = &wait}};
  app.advance(5 * ms);
  const crui::duration next = app.step();
  const crui::heap_use heap = app.heap();
  app.quit(static_cast<int>(next.ms + heap.total + heap.used + heap.largest_free + heap.blocks));

  frame_listener on_frame;
  band_listener on_band;
  crui::display plain{app, frame};
  crui::display themed{app, frame, crui::signal::dark};
  crui::display day{app, frame, &changed, crui::signal::day};
  crui::display typed{app, frame, crui::signal::dark_with_type};
  crui::display typed_day{app, frame, &changed, crui::signal::day_with_type};
  crui::display object{app, frame, on_frame, look};
  crui::display banded{app, band, &send};
  crui::display banded_object{app, band, on_band, look};
  picture_listener on_pictures;
  crui::display sliding{app, frame, on_pictures};
  sliding.slide_with(picture_room);
  static_cast<void>(sliding.slides_pictures() ? sliding.pictures_shown() : 0u);
  static_cast<void>(plain.width() + plain.height());
  static_cast<void>(plain.raw());
  static_cast<void>(frame.bytes());
  static_cast<void>(crui::screen_active());
  const crui::area all{0, 0, 320, 240};
  static_cast<void>(all == crui::area{});

  crui::pointer mouse{plain};
  crui::encoder bezel{plain};
  crui::encoder<4> small_knob{plain};
  crui::encoder_feed wheel = bezel.handle();
  if (!wheel || !wheel.turn(crui::counter{1}) || !wheel.press() || !wheel.release()) return 22;
  if (!bezel.turn(crui::counter{-1}) || !bezel.press() || !bezel.release() || bezel.raw() == nullptr) return 23;
  static_cast<void>(small_knob.raw());
  static_assert(crui::encoder_feeder<editor_window>);
  editor_window window{app};
  crui::display windowed{app, frame, window};
  crui::pointer fed{windowed, window};
  crui::encoder fed_knob{windowed, window};
  static_cast<void>(fed_knob.raw());
  crui::pointer tuned{plain, crui::gesture_limits{.swipe_distance = 30 * px}};
  static_cast<void>(tuned.raw());
  crui::pointer signal_limits{plain, crui::signal::gesture};
  static_cast<void>(signal_limits.raw());
  static_cast<void>(fed.handle());
  const crui::pointer_feed feed = mouse.handle();
  if (!feed || !(feed == feed) || !feed(crui::point{1, 1}, crui::released)) return 21;
  windowed.hide();
  windowed.show();
  windowed.set_visible(windowed.visible());
  static_cast<void>(crui::display_of(windowed.screen()).width());
  static_assert(crui::loop_source<editor_window> && crui::waiting_loop_source<editor_window>);
  static_assert(crui::attached_panel<editor_window> && crui::hideable_panel<editor_window> && crui::pointer_feeder<editor_window>);
  if (!window.loop.joined()) return 22;
  const crui::point at{10, 20};
  if (!mouse.press(at) || !mouse.move({11, 20}) || !mouse.release() || !mouse.feed(at, crui::released)) return 20;
  static_assert(std::same_as<decltype(crui::pointer_sample{at, crui::pressed}.state), crui::contact>);
  crui::pointer<4> small{plain};
  crui::pointer panel{plain, [] { return crui::pointer_sample{{1, 2}, crui::pressed}; }};
  static_cast<void>(small.raw() == panel.raw());
  static_assert(crui::most_pointer_samples >= 16);
  crui::touch panel_of_two{plain};
  crui::touch<4> few{plain};
  crui::touch fed_fingers{windowed, window};
  crui::touch tuned_fingers{plain, crui::gesture_limits{.swipe_distance = 30 * px}};
  static_cast<void>(few.raw() == fed_fingers.raw() || tuned_fingers.raw() == nullptr);
  const crui::touch_feed two = panel_of_two.handle();
  const crui::point both[]{{10, 20}, {30, 40}};
  if (!two || !(two == two) || !two(0, at, crui::released) || !two.seen(both)) return 24;
  if (!panel_of_two.press(0, at) || !panel_of_two.move(0, {11, 20}) || !panel_of_two.release(0)) return 25;
  if (!panel_of_two.feed(1, at, crui::pressed) || !panel_of_two.seen(both)) return 26;
  static_assert(crui::touch_feeder<editor_window> && crui::touch<>::fingers == 2);
  auto root = crui::mount<ui>(plain.screen());
  if (!root) return root.error() == crui::mount_error::out_of_memory ? 1 : 2;

  static_assert(std::same_as<decltype(root->get<"speedo">()), crui::view<"arc">>);
  static_assert(std::same_as<decltype(root->get<"title">()), crui::view<"label">>);
  static_assert(std::same_as<decltype(root->get<"power">()), crui::view<"switch">>);
  static_assert(std::same_as<decltype(root->get<"count">()), crui::view<"spinbox">>);
  static_assert(std::same_as<decltype(root->get<"card">()), crui::view<"obj">>);
  static_assert(std::same_as<decltype(root->get<"reset">()), crui::view<"button">>);
  static_assert(std::same_as<decltype(root->get<"speedo">().get<"value">()), std::int32_t>);
  static_assert(std::same_as<decltype(root->get<"speedo">().get<"rotation">()), crui::angle>);
  static_assert(std::same_as<decltype(root->get<"picture">().get<"rotation">()), crui::decidegrees>);
  static_assert(std::same_as<decltype(root->get<"title">().get<"text">()), char*>);
  static_assert(std::same_as<decltype(root->get<"title">().get<"height">()), std::int32_t>);

  crui::view<"arc"> dial = root->get<"speedo">();
  dial.set({.value = 60}).set<"value">(61);
  dial.set<"value", "range">(62, {0, 100});
  const crui::obj any = dial;
  static_cast<void>(any == root->root());
  static_cast<void>(dial.raw());
  if (!dial) return 3;
  crui::view<"label"> made = any.add<"label">();
  static_cast<void>(crui::view<"label">::create(any));
  made.on<LV_EVENT_CLICKED>([] {});  // C API

  crui::weak<crui::view<"label">> watched{made};
  crui::owned<crui::view<"label">> kept{made};
  static_cast<void>(watched.get());
  static_cast<void>(watched.expired());
  static_cast<void>(kept.get());
  static_cast<void>(kept.release());
  kept.reset();

  if (!crui::write_png(plain.screen(), "screen.png")) return 4;
  if (auto written = crui::write_new_png(plain.screen(), "new.png"); !written)
    return written.error() == crui::png_error::file_exists ? 5 : 6;
  const auto bytes = crui::encode_png(plain.screen());
  static_assert(std::same_as<decltype(bytes->size()), std::size_t>);

  static_cast<void>(crui::place<ui>(plain.screen()));
  static_cast<void>(root->detach());

  if (page || page.has_value()) return 7;
  if (page.error() != crui::mount_error::not_mounted) return 8;
  if (!page.mount(plain.screen())) return 9;
  static_cast<void>((*page).root());
  page.unmount();
  if (!page.mount(plain.screen())) return 10;
  alignas(crui::mounted<ui>) std::array<std::byte, crui::storage_size<ui>> memory;
  crui::mounted<ui>& in_memory = crui::mount_in<ui>(memory, plain.screen());
  std::destroy_at(&in_memory);
  crui::mounted<ui> direct{plain.screen()};
  if (!slot.mount<popup>(plain.screen())) return 11;
  if (!slot.has_value() || !slot || !slot.holds<popup>()) return 12;
  const crui::held<popup> handle = slot.get<popup>();
  if (!handle || !handle.has_value() || !handle->root() || !(*handle).root()) return 14;
  const std::optional<int> which = slot.visit([](crui::held<ui>) { return 1; }, [](auto) { return 2; });
  const int or_empty = slot.visit([](auto) { return 1; }, [](crui::not_mounted) { return 0; });
  slot.visit([](crui::held<popup>) {}, [](auto) {});
  static_assert(std::same_as<decltype(slot.visit([](auto) { return 1; })), std::optional<int>>);
  static_assert(std::same_as<decltype(slot.visit([](auto) { return 1; }, [](crui::not_mounted) { return 0; })), int>);
  static_assert(std::same_as<decltype(slot.visit([](auto) {})), void>);
  static_assert(std::same_as<decltype(slot.visit([](crui::held<ui>) { return 1; }, [](auto) { return 2.5; },
                                                 [](crui::not_mounted) { return 0; })),
                             double>);
  static_assert(std::same_as<decltype(slot.visit<long>([](auto) { return 1; })), std::optional<long>>);
  slot.visit<void>([](auto) { return 1; });
  slot.unmount();
  auto paged = crui::mount<pager>(plain.screen());
  auto waiting = crui::mount<spinner_while_busy>(plain.screen());
  current_page = screen_page::popup_page;
  busy = true;
  crui::settle();
  if (!paged || !waiting) return 15;
  auto slid = crui::mount<sliding_pages>(plain.screen());
  if (!slid) return 16;
  if (slot.error() != crui::mount_error::not_mounted || which.value_or(0) + or_empty < 0) return 13;
  static_cast<void>(direct.root());
  crui::application::options none{};
  static_cast<void>(none.clock == crui::host.clock);
  const crui::scenario_sink quiet = [](std::string_view) {};
  crui::scenario told{"told", quiet};
  told.step("Look at the screen");
  crui::track seen{plain.screen()};
  static_assert(std::same_as<decltype(seen), crui::track<crui::track_places>>);
  static_assert(std::same_as<decltype(seen.moved()), crui::point>);
  told.expect("It stands still", seen.still() && seen.one_way() && !seen.full() && seen.longest_step() == crui::point{});
  if (seen.size() > 0 && (seen.first() != seen.last() || seen[0] != seen.first() || seen.moved() != crui::point{})) return 17;
  static_cast<void>(crui::sighting{}.hidden);
  static_assert(std::same_as<decltype(crui::now()), crui::duration>);
  static_cast<void>(crui::widget_at(plain, crui::point{}) == plain.screen());
  static_cast<void>(crui::widget_with_text(plain, "text") == plain.screen());
  static_assert(std::same_as<decltype(crui::area_of(plain.screen())), crui::area>);
  static_assert(crui::middle(crui::area{0, 0, 10, 10}) == crui::point{5, 5});
  static_assert(std::same_as<decltype(crui::middle(plain.screen())), crui::point>);
  static_assert(std::same_as<decltype(crui::has_state<"checked">(plain.screen())), bool>);
  static_assert(std::same_as<decltype(crui::settled(plain)), crui::task<bool>> && crui::settles_within.ms > 0);
  static_assert(std::same_as<decltype(crui::settled(plain, crui::finger_read)), crui::task<bool>>);
  static_assert(crui::scenario_finger<decltype(mouse)> && crui::finger_read.ms > 0);
  static_assert(std::same_as<decltype(crui::tap(mouse, crui::point{})), crui::task<>>);
  static_assert(std::same_as<decltype(crui::press_and_hold(mouse, crui::point{}, crui::finger_read)), crui::task<>>);
  static_assert(std::same_as<decltype(crui::drag(mouse, crui::finger_stroke{.from = {}, .to = {}, .takes = {}})), crui::task<>>);
  static_assert(crui::longest_scenario_line > 0 && crui::most_watched > 0);
  static_assert(crui::scenario_host_options{}.most_steps > 0);
  static_assert(crui::scenario_frame<crui::frame<8, 8>> && !crui::scenario_frame<int>);
  struct listed {
    std::string_view name, title;
    crui::task<> (*run)(crui::scenario&, int);
  };
  static_assert(crui::host_journey<listed, int>);
  static_assert(!std::is_copy_constructible_v<crui::scenario_host>);
  const crui::scenario_screenshot shot = [](std::string_view, int) {};
  const crui::scenario_screencast cast = [](std::string_view, int) {};
  crui::scenario pictured{"pictured", quiet, crui::scenario_options{.name = "pictured", .screenshot = shot, .screencast = cast}};
  static_assert(std::same_as<decltype(pictured.steps()), int>);
  if (pictured.was_skipped()) pictured.skipped("not here");
  crui::say_run(quiet, "commit", "desk");
  static constinit crui::frame<8, 8> drawn_into;
  static_assert(std::same_as<decltype(crui::encode_png(drawn_into)), std::vector<std::uint8_t>>);
  if (!crui::write_png(drawn_into, "drawn_into.png")) return 118;
  static_cast<void>(crui::undrawn_text(plain).label == plain.screen());
  static_cast<void>(crui::undrawn{}.character);
  told.throughout("Nothing is drawn as a box", [] { return true; });
  told.look();
  if (told.watching() != 1) return 19;
  seen.restart();
  told.measure("places", 1, "places");
  told.done();
  if (!told.finished() || told.passed() + told.failed() != 2) return 18;
  static_cast<void>(told.succeeded() && crui::play(app, told, crui::duration{10}, 1));
  return app.run();
}

// ---- lists ------------------------------------------------------------------------

struct track_id {
  int value;
};
struct track {
  track_id id;
  const char* title;
  crui::counter plays;
};

constinit crui::list<track, 8> tracks;
constinit crui::state picked{track_id{0}};
void row_built(crui::obj, const track&) {}

constexpr auto track_row = crui::row[crui::label({.id = "title", .text = crui::bind(&track::title)}),
                                   crui::label({.text = crui::bind(&track::plays, "{} plays")})];
constexpr auto playlist = crui::column[
    crui::each(tracks, &track::id, {.on_row = &row_built, .selected = crui::bind(picked)})[track_row]];
constexpr auto playlist_call = crui::column(
    {.size = {100 * pct, crui::size_content}},
    crui::each(tracks, &track::id, {.on_row = &row_built, .selected = crui::bind(picked)}, track_row));
constexpr auto playlist_plain = crui::column(crui::each(tracks, &track::id, track_row));
// A row written in the call: a temporary, which the deleted fallback of crui::each would bind better
// than a const reference.
constexpr auto playlist_inline = crui::column(crui::each(tracks, &track::id, crui::label({.text = crui::bind(&track::title)})));
static_assert(std::same_as<std::remove_const_t<decltype(playlist_inline)>,
                           decltype(crui::column[crui::each(tracks, &track::id)[crui::label({.text = crui::bind(&track::title)})]])>);
static_assert(std::same_as<std::remove_const_t<decltype(playlist_plain)>,
                           decltype(crui::column[crui::each(tracks, &track::id)[track_row]])>);

// A window on a list: the rows it shows, where a state says the list stands.
constinit crui::state list_pan{0 * px};
constexpr crui::visible_options window_options{.at = crui::bind(list_pan), .row_size = 40 * px, .rows = 5};
constexpr auto window = crui::group(
    crui::each_visible(tracks, {.at = crui::bind(list_pan), .row_size = 40 * px, .rows = 5}, track_row));
constexpr auto window_named = crui::group(crui::each_visible(tracks, window_options, track_row));
static_assert(std::same_as<decltype(window), decltype(window_named)>);

static_assert(std::same_as<decltype(crui::bind(&track::title)), crui::detail::row_binding<const char*>>);
static_assert(std::same_as<decltype(crui::bind(&track::plays, "{} plays")), crui::detail::row_formatted_binding<crui::counter>>);
static_assert(crui::list<track, 8>::capacity() == 8);

int use_lists(crui::obj screen) {
  auto root = crui::mount<playlist>(screen);
  if (!root) return 1;
  const std::expected<void, crui::list_error> added = tracks.push_back({{1}, "Intro", {}});
  if (!added) return added.error() == crui::list_error::full ? 2 : 3;
  if (!tracks.insert(0, {{2}, "Outro", {}})) return 4;
  const track more[] = {{{3}, "Bridge", {}}};
  if (!tracks.assign(more)) return 5;
  tracks.update(0, [](track& t) { ++t.plays; });
  tracks.move(0, 0);
  int sum = static_cast<int>(tracks.size()) + (tracks.empty() ? 1 : 0) + (tracks.telling() ? 1 : 0);
  for (const track& t : tracks) sum += t.id.value + tracks[0].plays.value + tracks.count().get().value;
  const crui::row_view<track_row> first{crui::obj{lv_obj_get_child(root->root().raw(), 0)}};  // C API
  static_assert(std::same_as<decltype(first.get<"title">()), crui::view<"label">>);
  static_cast<void>(first.root());
  tracks.erase(0);
  tracks.clear();
  return sum;
}

// ---- tasks ------------------------------------------------------------------------


// What crui::in gives, and the struct that it animates.
template <class T>
inline constexpr bool is_view_in = false;
template <crui::detail::fixed W, lv_style_selector_t S>  // C API
inline constexpr bool is_view_in<crui::view_in<W, S>> = true;
static_assert(is_view_in<decltype(crui::in<"knob", "pressed">(std::declval<crui::view<"arc">>()))>);
static_assert(std::same_as<decltype(crui::animatable_style<>{}.arc_width), crui::from_to<crui::length>>);

static_assert(crui::gesture_settings<crui::gesture_limits>);
crui::state<crui::percent> hold_progress{crui::percent{0}};
crui::state<crui::length> drag_pan{0 * px};
crui::state<crui::counter> drag_level{crui::counter{0}};
crui::state<crui::scale> drag_zoom{crui::scale{256}};
crui::state<crui::angle> drag_heading{0 * deg};
crui::state<crui::decidegrees> drag_fine_heading{0 * deg};
crui::state<crui::length> drag_down{0 * px};
static_assert(crui::scale{}.raw() == 256 && crui::scale{384} == crui::scale{.count = 384});
void on_swipe(crui::swipe) {}
constexpr auto swipe_page = crui::box({.id = "swipes", .on_swiped = &on_swipe});
void on_turn(crui::counter) {}
constexpr auto turn_ring = crui::box({.id = "turns", .on_turned = &on_turn});
static_assert(crui::detail::encoder_capacity<crui::most_encoder_samples>);

crui::task<> count_clicks(crui::view<"button"> button, crui::view<"arc"> arc) {
  const crui::swipe direction = co_await crui::swiped(button);
  static_cast<void>(direction);
  co_await crui::swiped<crui::swipe::left, crui::swipe::right>(button);
  const crui::counter steps = co_await crui::turned(arc);
  static_cast<void>(steps);
  const bool held = co_await crui::hold(button, 1 * sec, hold_progress);
  static_cast<void>(held);
  const crui::drag_speed left_at = co_await crui::dragged(
      button, crui::drag_options{.starts_after = 12 * px,
                                 .x = crui::against_finger(drag_pan, 0 * px, 100 * px),
                                 .y = crui::with_finger(drag_level, crui::counter{0}, crui::counter{9})});
  const crui::per_second sideways = left_at.x;
  co_await crui::dragged(
      button, {.scale = crui::with_pinch(drag_zoom, crui::scale{128}, crui::scale{1024}),
               .turn = crui::with_twist(drag_heading),
               .x = crui::with_finger(drag_pan, -100 * px, 100 * px),
               .y = crui::with_finger(drag_down, -100 * px, 100 * px)});
  co_await crui::dragged(button, {.turn = crui::with_twist(drag_fine_heading)});
  static_cast<void>(sideways.value);
  co_await button.next().clicked;
  co_await button.next().value_changed;
  co_await crui::sleep(100 * ms);
  const speed_t now = co_await crui::changed(speed);
  static_cast<void>(now);
  const bool finished = co_await crui::animate(arc, {.value = {0, 100}}, 300 * ms);
  static_cast<void>(finished);
  co_await crui::animate(arc, {.width = {80 * px, 120 * px}}, 200 * ms, crui::ease::in_quad);
  co_await crui::animate(indent, 24 * px, 200 * ms, crui::ease::out);  // a state: what follows it follows the move
  co_await crui::animate(arc, {.rotation = {0 * deg, 90 * deg}}, 200 * ms, tok.motion.fall);
  co_await crui::animate(arc, {.value = {0, 1}}, 200 * ms, crui::bezier{0.33, 0, 0.67, 0.33});
  // Local style values: of the main part, and of a part and a state behind crui::in.
  co_await crui::animate(arc, {.opa = {0 * pct, 100 * pct}}, 220 * ms);
  co_await crui::animate(arc, {.translate_y = {0 * px, -24 * px}}, 220 * ms, crui::ease::out_quad);
  co_await crui::animate(crui::in<"indicator">(arc), {.arc_width = {2 * px, 8 * px}}, 120 * ms);
  co_await crui::animate(crui::in<"pressed">(arc), {.transform_scale = {256, 280}}, 120 * ms);
  co_await crui::animate(crui::in<"knob", "pressed">(arc), {.opa = {20 * pct, 100 * pct}}, 120 * ms);
  co_await button.next().gone;
}

crui::task<bool> confirm(crui::view<"button"> ok, crui::view<"button"> cancel) {
  const std::size_t which = co_await crui::first(ok.next().clicked, crui::sleep(1 * sec));
  static_cast<void>(which);
  co_return co_await crui::first(ok.next().clicked.then([] { return true; }),
                               cancel.next().clicked.then([] { return false; }),
                               crui::changed(current_mode).then([](mode m) { return m == mode::off; }),
                               crui::sleep(5 * sec).then([] { return false; }));
}

crui::task<> ask(crui::view<"button"> ok, crui::view<"arc"> arc, crui::ui_scheduler& ui_thread) {
  const bool yes = co_await confirm(ok, ok);
  static_cast<void>(yes);
  co_await ui_thread.schedule();
  static_cast<void>(crui::spawn(count_clicks(ok, arc)));
  static_cast<void>(crui::spawn(count_clicks(ok, arc), arc));
}

void use_scheduler() {
  crui::ui_scheduler ui_thread;
  crui::ui_scheduler slow{100 * ms};
  if (ui_thread && slow) static_cast<void>(ui_thread.post([] {}));
}

constexpr crui::easing eases[] = {
    crui::easing{},           crui::ease::linear,      crui::ease::in,        crui::ease::out,          crui::ease::in_out,
    crui::ease::overshoot,    crui::ease::bounce,      crui::ease::step,      crui::ease::in_sine,      crui::ease::out_sine,
    crui::ease::in_out_sine,  crui::ease::in_quad,     crui::ease::out_quad,  crui::ease::in_out_quad,  crui::ease::in_cubic,
    crui::ease::out_cubic,    crui::ease::in_out_cubic, crui::ease::in_quart, crui::ease::out_quart,    crui::ease::in_out_quart,
    crui::ease::in_quint,     crui::ease::out_quint,   crui::ease::in_out_quint, crui::ease::in_expo,   crui::ease::out_expo,
    crui::ease::in_out_expo,  crui::ease::in_circ,     crui::ease::out_circ,  crui::ease::in_out_circ,  crui::ease::in_back,
    crui::ease::out_back,     crui::ease::in_out_back, crui::easing{line},    crui::easing{tok.motion.fall}};

// ---- parts: the concepts that constrain their parameters --------------------------

constexpr auto heading(const char* name, const crui::font_value auto& font) {
  return crui::label({.text = name, .style = {.text_font = font}});
}
constexpr auto filled(crui::token_of<lv_color_t> auto fill, crui::style_value auto extra) {
  return crui::box({.style = extra | crui::style({.bg_color = fill})});
}
constexpr auto framed(crui::tree_node auto content) {
  return crui::group[content];
}
constexpr auto stepper(const char* name, const crui::dependency auto& count, crui::tree_handler auto fewer) {
  return crui::row[crui::label({.text = name}), crui::button({.on_clicked = fewer}), crui::label({.text = crui::bind(count, "{}")})];
}
// Clang (21) cannot read `template <crui::dependency auto& Count>`; the requires clause means the same.
template <auto& Count>
  requires crui::dependency<std::remove_cvref_t<decltype(Count)>>
constexpr auto counting() {
  return stepper("Count", Count, [] { Count.update([](crui::counter c) { return ++c; }); });
}

constexpr auto parts = framed(crui::column[heading("Parts", label_font), filled(tok.color.ink, card),
                                         stepper("Clicks", clicks, &reset), counting<clicks>()]);
static_assert(crui::tree_node<decltype(parts)> && crui::token_value<decltype(tok.color.ink)>);
static_assert(crui::token_of<decltype(tok.color.ink), lv_color_t> && crui::style_value<decltype(card)>);  // C API
static_assert(crui::font_value<decltype(label_font)> && crui::font_value<decltype(crui::raw(odd_font))> && crui::view_value<crui::obj>);
static_assert(crui::dependency<decltype(over_limit)> && crui::event_handler<decltype(&reset)> && crui::tree_handler<decltype(&reset)> && crui::state_value<bool>);

// ---- choosing by value ------------------------------------------------------------

constexpr const char* name_of(mode m) {
  return crui::match(m)(crui::is<mode::off>.then([] { return "Off"; }),
                      crui::is<mode::eco, mode::sport>.then([] { return "On"; }));
}
constexpr int level_of(int n) {
  return crui::match(n)(crui::is<1, 2>.then([] { return 0; }), crui::otherwise.then([](int other) { return other; }));
}

// ---- documents and agents ---------------------------------------------------------

using screens = crui::runtime<"obj", "label", "arc">;

int use_runtime(crui::obj parent) {
  auto loaded = screens::load(R"({"type": "label", "id": "title", "props": {"text": "Hi"}})", parent);
  if (!loaded) {
    const crui::load_failure why = loaded.error();
    return why.error == crui::load_error::malformed ? static_cast<int>(why.at.size()) : 1;
  }
  std::string text;
  loaded->dump([&](std::string_view piece) { text += piece; });
  screens::dump(loaded->root(), [&](std::string_view piece) { text += piece; });
  static_cast<void>(loaded->id_of(loaded->find("title")));
  static_cast<void>(loaded->apply(R"({"title": {"text": "Ho"}})"));

  const crui::mcp::options who{.name = "uses", .version = "1", .screenshot_directory = ""};
  static_assert(crui::mcp::handshake_versions.size() == 4);
  crui::mcp::server<"obj", "label"> agent{parent, who};
  agent.serve(stdin, stdout);
  return static_cast<int>(agent.handle("{}").size() + crui::mcp::protocol_version.size());
}

std::size_t use_json(std::string_view text) {
  const auto document = crui::json::value::parse(text);
  if (!document || !document->is(crui::json::kind::object)) return 0;
  const crui::json::member first = document->member_at(0);
  const crui::json::value list = (*document)["list"];
  std::size_t walked = 0;
  const crui::json::items<crui::json::member> members = document->members();
  for (const crui::json::member m : members) walked += m.key.size();
  for (const crui::json::value element : list.elements()) walked += element.text().size();
  if (walked == 0) return 1;
  std::string out;
  auto sink = [&](std::string_view piece) { out += piece; };
  static_assert(crui::json::sink<decltype(sink)>);
  crui::json::write_string(sink, first.key);
  crui::json::write_number(sink, 3);
  if (list.type() != crui::json::kind::array || !list.at(0).boolean() || list.at(1).number() > 1) return 1;
  return out.size() + list.size() + list.text().size() + first.text.size() + list.at(2).string().size();
}

// ---- repetition ---------------------------------------------------------------------

enum class subpage { none, print, scan };
struct subpage_icons {
  static constexpr char print[] = "P";
  static constexpr char scan[] = "S";
};
struct level {
  int percent;
};
constexpr level levels[] = {{90}, {50}};

constexpr auto tile = []<subpage Page> {
  return crui::button[crui::label({.text = crui::like<Page, subpage_icons>}), crui::label({.text = crui::name_of<Page>})];
};
static_assert(crui::repeat_part<decltype(tile)>);
constexpr auto home = crui::row[crui::label({.text = "header"}),
                              crui::for_each<subpage, crui::but<subpage::none>>(tile)];
constexpr auto gauges = crui::row[crui::for_each<levels>([]<level L> {
  return crui::bar({.range = {0, 100}, .value = {L.percent, false}});
})];

// Clang reads no annotation, so the members of a row type are repeated in a template that
// is never instantiated: GCC checks the name, and tests/for_each.cpp runs it.
template <class Row>
constexpr auto details_of() {
  return crui::column[crui::for_each_field<Row>([]<crui::field F> {
    return crui::row[crui::label({.text = F.caption}), crui::label({.text = F.text()})];
  })];
}
constexpr crui::caption<6> owner_caption{"owner"};
static_assert(owner_caption.sv() == "owner");

}  // namespace api_uses

// ---- a display that follows a state --------------------------------------------------

void follows_a_mode(crui::display& display, crui::state<crui::signal::mode>& mode) {
  display.follow(mode, {crui::signal::day, crui::signal::dark});
  mode = crui::signal::mode::dark;
}

// ---- looks --------------------------------------------------------------------------

// The project names its tokens and typeface once, before the first look.
template <>
inline constexpr crui::design_of<decltype(api_uses::tok)> crui::design<crui::override>{
    .tokens = api_uses::tok, .type = crui::typeface({{"Barlow", 500, api_uses::barlow_ttf}})};
// A design without fonts, and a second design for a part library.
struct plain_design {};
template <>
inline constexpr crui::design_of<decltype(api_uses::tok)> crui::design<plain_design>{.tokens = api_uses::tok};

// What a finger presses on a dense panel.
struct dense_panel;
template <>
inline constexpr auto crui::touch_target<dense_panel> = 94 * crui::px;

// The designs of the two modes, in the order of the enumerators of the state a display follows.
struct night_panel;
template <>
inline constexpr auto crui::display_themes<night_panel> = crui::themes_of<api_uses::look, crui::signal::dark>;

template <>
inline constexpr crui::mode_designs_of<crui::override, crui::override> crui::mode_designs<crui::override>{};

// A font that a file of its own draws. A file that defines the object does so before it names it.
template <>
const crui::drawn_font crui::font_object<"text.label"> = crui::draw<"text.label">(api_uses::type);

namespace api_uses {

constexpr auto printed = crui::button({.style = crui::look<"tile"> | crui::look<"tile-print">});
constexpr auto listed = crui::look<"tile tile-print tile-ink-level">;
constexpr auto with_layer = crui::look<"tile"> | crui::on("checked", {.bg_opa = tok.opacity.half});
static_assert(crui::style_value<decltype(listed)> && crui::style_value<decltype(with_layer)>);
constexpr auto per_page = []<subpage Page> {
  return crui::button({.style = crui::look<"tile"> | crui::look_of<"tile", Page>});
};
constexpr auto pages = crui::row[crui::for_each<subpage, crui::but<subpage::none>>(per_page)];
template <class Design = crui::override>
constexpr auto chip = crui::box({.style = crui::look<"tile-print", Design>});
constexpr auto chips = crui::row[chip<>, chip<plain_design>];

// A look whose styles follow the mode of a display that follows a state.
constexpr auto follows_the_mode = crui::box({.look = crui::mode_look<"tile">, .style = {.radius = crui::raw(3 * px)}});

// A font that another file draws: named here, defined in the file that draws it.
constexpr auto split_label = crui::font_of<"text.label">;
static_assert(std::same_as<decltype(split_label), const crui::token<const lv_font_t*>>);  // C API
constexpr auto split_text = crui::label({.text = "a", .style = {.text_font = split_label}});

}  // namespace api_uses

// A picture that a file of its own decodes. A file that defines the object does so before it names it.
template <>
const crui::decoded_image crui::image_object<"dot"> = *crui::image_file<api_uses::picture_png>;

namespace api_uses {

constexpr auto split_picture = crui::image({.src = crui::image_of<"dot">});
static_assert(std::same_as<decltype(crui::image_of<"dot">), const lv_image_dsc_t* const>);  // C API

}  // namespace api_uses

// The features of a program and the journeys that verify them.
namespace api_uses {

struct traced_features {
  struct basket {
    static constexpr crui::feature about{
      .title = "The basket", .tells = "What the buyer has chosen.", .chapter = crui::no_chapter<"told at the till">};
    static constexpr crui::use_case add{.says = "A tap on a thing puts it into the basket"};
    static constexpr crui::edge_case empty{.says = "An empty basket says so"};
    static constexpr crui::use_case smell{.says = "The buyer smells the coffee",
                                          .proof = crui::unverified<"needs a nose">};
  };
};

inline void a_sale() {}

struct traced_runs {
  static constexpr crui::journey<&a_sale, traced_features::basket::add> sale{.title = "A sale"};
  static constexpr crui::journey<&a_sale, traced_features::basket::empty> nothing{
    .title = "Nothing chosen", .place = crui::on_desk<"needs a clock that is moved in steps">};
};

static_assert(crui::every_case_is_verified<traced_features, traced_runs>());
static_assert(std::same_as<decltype(crui::traced_cases<traced_features>), const std::span<const crui::traced_case>>);
static_assert(std::same_as<decltype(crui::traced_journeys<traced_runs>[0].name), const char*>);
static_assert(std::same_as<decltype(crui::traced_journeys<traced_runs>[0].desk_only), const char*>);
inline void run_the_first() { crui::traced_journey<void (*)()>{"sale", "A sale", &a_sale, ""}.run(); }
static_assert(std::same_as<
  decltype(crui::traced_links<traced_features, traced_runs>), const std::span<const crui::traced_link>
>);
static_assert(std::same_as<decltype(crui::traced_cases<traced_features>[0].tells), const char*>);
static_assert(std::same_as<decltype(crui::features_json<traced_features, traced_runs>()), std::string>);
static_assert(std::same_as<decltype(traced_runs::sale.title), crui::sentence>);
static_assert(std::same_as<decltype(traced_runs::nothing.place), crui::journey_place>);
static_assert(std::same_as<decltype(traced_features::basket::smell.proof), crui::case_proof>);
static_assert(std::same_as<decltype(traced_features::basket::about.chapter), crui::feature_chapter>);
static_assert(std::same_as<decltype(crui::traced_cases<traced_features>[0].no_chapter), const char*>);
static_assert(traced_runs::sale.run == &a_sale && crui::sentence{"four"}.view().size() == 4);

}  // namespace api_uses
