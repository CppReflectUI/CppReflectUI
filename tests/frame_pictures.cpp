// crui::shown on a display of a frame that was given room for pictures and whose panel takes none: the display
// lays the pictures into its frame itself, so a host slides its pages the way a board does.

#include <crui/crui.hpp>
#include <crui/shown.hpp>

#include "check.hpp"

#include <cstddef>
#include <cstdint>

namespace {

using namespace crui::units;

constexpr std::int32_t width = 200;
constexpr std::int32_t height = 100;
constexpr int slide_ms = 200;
constexpr int step_ms = 10;
// A switch waits for the next refresh and LVGL moves an animation once in each of its periods, so a slide ends
// later than its time: twice the time is past it.
constexpr int steps_past_a_slide = 2 * slide_ms / step_ms;
constexpr int steps_into_a_slide = slide_ms / step_ms / 2;
// A place near each edge of the screen and one in its middle: while two pages slide, one covers the place near one
// edge and the other the place near the opposite edge.
constexpr std::int32_t near = 4;
constexpr std::int32_t far_x = width - near;
constexpr std::int32_t far_y = height - near;
constexpr std::int32_t mid_x = width / 2;
constexpr std::int32_t mid_y = height / 2;

enum class step { one, two, upper, lower };
constinit crui::state<step> current{step::one};

constexpr lv_color_t red{.blue = 40, .green = 40, .red = 220};
constexpr lv_color_t green{.blue = 40, .green = 200, .red = 40};

template <const lv_color_t& Color>
constexpr auto page_of_color() {
  return crui::group({.size = {width * px, height * px}, .style = {.bg_color = crui::raw(Color), .bg_opa = crui::raw(crui::opa::cover)}});
}
constexpr auto page_one = page_of_color<red>();
constexpr auto page_two = page_of_color<green>();
constexpr auto page_upper = page_of_color<red>();
constexpr auto page_lower = page_of_color<green>();

constexpr auto from_right = crui::transition({.x = {width * px, 0 * px}}, slide_ms * ms);
constexpr auto to_left = crui::transition({.x = {0 * px, -width * px}}, slide_ms * ms);
constexpr auto from_left = crui::transition({.x = {-width * px, 0 * px}}, slide_ms * ms);
constexpr auto to_right = crui::transition({.x = {0 * px, width * px}}, slide_ms * ms);
constexpr auto from_above = crui::transition({.y = {-height * px, 0 * px}}, slide_ms * ms);
constexpr auto to_below = crui::transition({.y = {0 * px, height * px}}, slide_ms * ms);

constexpr auto pages = crui::group(
    {.size = {width * px, height * px}},
    crui::shown(current, {.enter = from_right, .leave = to_left, .enter_back = from_left, .leave_back = to_right},
                crui::is<step::one>(page_one), crui::is<step::two>(page_two),
                crui::is<step::upper>(page_upper, {.leave = to_below}),
                crui::is<step::lower>(page_lower, {.enter = from_above})));

constinit crui::frame<width, height> frame;
crui::pictures<width, height, 2> room;

// What the panel was told: how often, and how often that the whole frame changed.
constinit int told = 0;
constinit int told_whole = 0;
void changed(crui::area where) {
  ++told;
  if (where.x == 0 && where.y == 0 && where.width == width && where.height == height) ++told_whole;
}

void run(crui::application& app, int steps) {
  for (int i = 0; i < steps; ++i) app.advance(step_ms * ms), app.step();
}

// Two bytes of the frame's pixel at a place: enough to tell the two pages apart.
unsigned pixel_at(std::int32_t x, std::int32_t y) {
  const std::size_t pixel = frame.stride / static_cast<std::size_t>(width);
  const auto bytes = frame.bytes();
  const std::size_t at = static_cast<std::size_t>(y) * frame.stride + static_cast<std::size_t>(x) * pixel;
  return std::to_integer<unsigned>(bytes[at]) << 8 | std::to_integer<unsigned>(bytes[at + 1]);
}

// The colors of the two pages in the frame, read while each stands, and of the screen with no page on it.
struct colors {
  unsigned one;
  unsigned two;
  unsigned screen;
};

// Whether the middle row and the middle column of the frame show the two pages and nothing else: two pages that
// slide along one line cover the screen between them, so anything else is the screen under them, which LVGL
// draws when something was marked as the slide began, or a page that stands where it should not.
bool shows_only(colors page) {
  for (std::int32_t x = 0; x < width; ++x)
    if (const unsigned here = pixel_at(x, mid_y); here != page.one && here != page.two) return false;
  for (std::int32_t y = 0; y < height; ++y)
    if (const unsigned here = pixel_at(mid_x, y); here != page.one && here != page.two) return false;
  return true;
}

// Steps until the frame shows `first` near its first edge and `last` near its last, along x or along y. Each
// frame on the way shows the two pages and nothing else.
bool comes_in_sight(crui::application& app, bool along_x, unsigned first, unsigned last, colors page) {
  for (int i = 0; i < steps_past_a_slide; ++i) {
    run(app, 1);
    check(shows_only(page));
    const unsigned at_first = along_x ? pixel_at(near, mid_y) : pixel_at(mid_x, near);
    const unsigned at_last = along_x ? pixel_at(far_x, mid_y) : pixel_at(mid_x, far_y);
    if (at_first == first && at_last == last) return true;
  }
  return false;
}

colors without_room_lvgl_draws_the_slide(crui::application& app, crui::display& display) {
  check(!display.slides_pictures());
  run(app, steps_into_a_slide);
  const unsigned screen = pixel_at(mid_x, mid_y);
  auto w = crui::mount<pages>(display.screen());
  run(app, steps_past_a_slide);
  const unsigned one = pixel_at(mid_x, mid_y);
  current = step::two;
  run(app, steps_past_a_slide);
  const unsigned two = pixel_at(mid_x, mid_y);
  check(display.pictures_shown() == 0 && one != two && screen != one && screen != two);
  current = step::one;
  run(app, steps_past_a_slide);
  return {one, two, screen};
}

void a_slide_to_the_side_is_laid_into_the_frame(crui::application& app, crui::display& display, colors page) {
  auto w = crui::mount<pages>(display.screen());
  run(app, steps_past_a_slide);
  check(display.slides_pictures() && pixel_at(mid_x, mid_y) == page.one);

  // The page that leaves stands partly past the left edge, the page that enters partly past the right one.
  const int whole_before = told_whole;
  current = step::two;
  check(comes_in_sight(app, true, page.one, page.two, page));
  const unsigned shown_in_the_slide = display.pictures_shown();
  check(shown_in_the_slide > 0 && told_whole > whole_before);  // each screen of pictures is a whole frame for the panel
  run(app, steps_past_a_slide);
  check(pixel_at(near, mid_y) == page.two && pixel_at(far_x, mid_y) == page.two);

  // LVGL draws again after the slide: a widget that is marked reaches the panel.
  const unsigned shown_after = display.pictures_shown();
  const int told_after = told;
  lv_obj_invalidate(w.root().raw());
  run(app, steps_into_a_slide);
  check(told > told_after && display.pictures_shown() == shown_after);

  // The way back comes from the left, also when LVGL still had something to draw as it began.
  lv_obj_invalidate(w.root().raw());
  current = step::one;
  check(comes_in_sight(app, true, page.one, page.two, page));
  check(display.pictures_shown() > shown_after);
  run(app, steps_past_a_slide);
  check(pixel_at(near, mid_y) == page.one && pixel_at(far_x, mid_y) == page.one);
}

void a_slide_from_above_is_laid_into_the_frame(crui::application& app, crui::display& display, colors page) {
  auto w = crui::mount<pages>(display.screen());
  run(app, steps_past_a_slide);
  const unsigned before = display.pictures_shown();

  current = step::upper;
  run(app, steps_past_a_slide);
  const unsigned before_the_slide_down = display.pictures_shown();
  check(before_the_slide_down > before && pixel_at(mid_x, mid_y) == page.one);

  // The page that enters stands partly past the top edge, the page that leaves partly past the bottom one.
  current = step::lower;
  check(comes_in_sight(app, false, page.two, page.one, page));
  check(display.pictures_shown() > before_the_slide_down);
  run(app, steps_past_a_slide);
  check(pixel_at(mid_x, near) == page.two && pixel_at(mid_x, far_y) == page.two);
  current = step::one;
  run(app, steps_past_a_slide);
}

// A page asked for again while it leaves: both pages turn round where they stand, so each frame to the end shows
// the two pages and nothing else. It holds for a slide LVGL draws and for one laid as pictures alike.
void a_slide_that_turns_round_shows_only_the_pages(crui::application& app, crui::display& display, colors page) {
  auto w = crui::mount<pages>(display.screen());
  run(app, steps_past_a_slide);

  current = step::two;
  check(comes_in_sight(app, true, page.one, page.two, page));
  const unsigned shown_before_the_turn = display.pictures_shown();
  current = step::one;
  for (int i = 0; i < steps_past_a_slide; ++i) run(app, 1), check(shows_only(page));
  check((display.pictures_shown() > shown_before_the_turn) == display.slides_pictures());
  check(pixel_at(near, mid_y) == page.one && pixel_at(far_x, mid_y) == page.one);

  // The slide is over: LVGL draws again and no picture is laid.
  const unsigned shown_after = display.pictures_shown();
  const int told_after = told;
  lv_obj_invalidate(w.root().raw());
  run(app, steps_into_a_slide);
  check(told > told_after && display.pictures_shown() == shown_after);
}

void a_tree_that_ends_in_a_slide_gives_the_frame_back(crui::application& app, crui::display& display, colors page) {
  unsigned shown_at_the_end = 0;
  {
    auto w = crui::mount<pages>(display.screen());
    run(app, steps_past_a_slide);
    current = step::two;
    check(comes_in_sight(app, true, page.one, page.two, page));
    shown_at_the_end = display.pictures_shown();
  }

  // The pages are gone: the frame shows the screen, no picture is laid, and a mark reaches the panel.
  run(app, steps_past_a_slide);
  check(display.pictures_shown() == shown_at_the_end);
  check(pixel_at(mid_x, mid_y) == page.screen);
  const int told_after = told;
  lv_obj_invalidate(display.screen().raw());
  run(app, steps_into_a_slide);
  check(told > told_after && display.pictures_shown() == shown_at_the_end);

  // The next tree slides as the first did.
  current = step::one;
  auto again = crui::mount<pages>(display.screen());
  run(app, steps_past_a_slide);
  current = step::two;
  check(comes_in_sight(app, true, page.one, page.two, page));
  check(display.pictures_shown() > shown_at_the_end);
  run(app, steps_past_a_slide);
  current = step::one;
  run(app, steps_past_a_slide);
}

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame, &changed};

  const colors page = without_room_lvgl_draws_the_slide(app, display);
  a_slide_that_turns_round_shows_only_the_pages(app, display, page);
  display.slide_with(room);
  a_slide_to_the_side_is_laid_into_the_frame(app, display, page);
  a_slide_from_above_is_laid_into_the_frame(app, display, page);
  a_slide_that_turns_round_shows_only_the_pages(app, display, page);
  a_tree_that_ends_in_a_slide_gives_the_frame_back(app, display, page);
  return failures == 0 ? 0 : 1;
}
