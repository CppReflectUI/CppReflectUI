// The map: its place, a finger that moves it, the bezel that zooms, the menu and the size of the street
// names. The map's centre is a named state: no widget shows where the map is.

#include "scenarios.hpp"

#include "../screens/pages.hpp"
#include "../town.hpp"

namespace watch::scenarios {

namespace {

constexpr int map_reads = 12;  // of one drag; two drags are more than a tile
// Reads of 10 ms past the three seconds the menu stays.
constexpr crui::duration menu_closes = 3400 * ms;
constexpr int too_many_turns         = 40;

// The menu's keys that have no text of their own to tap stand in two rows of three above DARK, while no route is held.
crui::task<> move_it(stage on, int way) {
  co_await drag(on, {.from = centre, .across_by = way, .pace = slow, .moves = map_reads});
}

// A long press opens the menu, and a tap on the key that reads `key` chooses it.
crui::task<> in_the_menu(crui::scenario& s, stage on, std::string_view key) {
  co_await press_long(on, centre);
  co_await tap_on(s, on, key);
}

crui::task<> the_map_shows_the_place(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on, 1);
  s.step("Press the bezel on the map's tile, before any place is told");
  co_await press_the_bezel(on);
  set_map_signal({.heard = 0, .fix = false});
  co_await crui::sleep(settled);
  s.expect("The map says that there is no place yet", shows(on, "NO PLACE YET"));
  s.step("A place arrives, without a fix");
  set_map_home(point_of(shown_latitude, shown_longitude, shown_zoom));
  on.write_the_tiles();
  set_map_signal({.heard = 2, .fix = false});
  co_await crui::sleep(settled);
  s.expect("It no longer says so", !shows(on, "NO PLACE YET"));
  s.expect("Two satellites are heard", shows(on, "2"));
  const picture kept = picture_of(on);
  s.step("The fix comes back");
  set_map_signal({.heard = 9, .fix = true});
  co_await crui::sleep(settled);
  s.expect("Nine satellites are heard", shows(on, "9"));
  s.expect("The place is drawn another way", differ(picture_of(on), kept));
  s.done();
}

crui::task<> missing_tiles_are_said(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on, 1);
  s.step("Press the bezel on the map's tile, with a place told and no tile yet");
  co_await press_the_bezel(on);
  set_map_home(point_of(shown_latitude, shown_longitude, shown_zoom));
  set_map_signal({.heard = 9, .fix = true});
  co_await crui::sleep(at_rest);
  s.expect("The map says that there are no tiles yet", shows(on, "NO TILES YET"));
  s.expect("With the time of day", shows(on, clock.get()));
  s.step("The tiles arrive");
  on.write_the_tiles();
  co_await crui::sleep(settled);
  s.expect("It no longer says so", !shows(on, "NO TILES YET"));
  s.expect("The time of day stays", shows(on, clock.get()));
  s.step("Drag the map to a place with no tiles");
  co_await move_it(on, -1);
  co_await move_it(on, -1);
  s.expect("It says so again", shows(on, "NO TILES YET") && shows(on, clock.get()));
  s.step("Those tiles arrive");
  on.write_the_tiles();
  co_await crui::sleep(settled);
  s.expect("It no longer says so", !shows(on, "NO TILES YET"));
  s.step("Turn the bezel a step back");
  co_await turn(on, -1);
  s.expect("The zoom takes the place of the time", shows(on, "ZOOM 14") && !shows(on, clock.get()));
  s.expect("Under it, that its tiles have not come", shows(on, "NO TILES YET"));
  co_await crui::sleep(at_rest);
  s.expect("Then the time of day is over it", shows(on, clock.get()) && shows(on, "NO TILES YET"));
  s.step("The tiles of that zoom arrive");
  on.write_the_tiles();
  co_await crui::sleep(settled);
  s.expect("Only the time of day is left", shows(on, clock.get()) && !shows(on, "NO TILES YET"));
  s.done();
}

crui::task<> a_finger_moves_the_map(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  const map_point home = map_centre();
  const picture there  = picture_of(on);
  s.step("Drag the map to the left, twice");
  co_await move_it(on, -1);
  co_await move_it(on, -1);
  const map_point gone{home.zoom, home.x + 2 * map_reads * a_way_a_read, home.y};
  s.expect("The map stays on the screen", nav.current() == screen::map);
  s.expect("It moved by the way of the finger", map_centre() == gone);
  s.expect("The way is longer than a tile", 2 * map_reads * a_way_a_read > tile_pixels);
  s.expect("The screen shows another place", differ(picture_of(on), there));
  s.step("Drag it back");
  co_await move_it(on, 1);
  co_await move_it(on, 1);
  s.expect("The map is where it was", map_centre() == home);
  s.done();
}

crui::task<> the_menu_brings_the_place_back(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  const map_point home = map_centre();
  s.step("Drag the map and tap it");
  co_await move_it(on, -1);
  const map_point moved_to = map_centre();
  s.expect("The map moved", moved_to != home);
  co_await tap(on, centre);
  s.expect("A tap leaves it where it is", nav.current() == screen::map && map_centre() == moved_to);
  s.step("Hold a finger on the map and tap HERE");
  co_await in_the_menu(s, on, "HERE");
  s.expect("The map is back at the place", map_centre() == home);
  s.expect("The menu is closed", !shows(on, "HERE"));
  s.step("Move it away and double tap");
  co_await move_it(on, -1);
  const map_point away = map_centre();
  for (int i = 0; i < 2; ++i) {
    on.finger.press(centre);
    co_await crui::sleep(one_read);
    on.finger.release();
    co_await crui::sleep(one_read);
  }
  co_await crui::sleep(settled);
  s.expect("The same ground is one zoom nearer", map_centre() == at_zoom(away, away.zoom + 1));
  s.step("Choose HERE");
  co_await in_the_menu(s, on, "HERE");
  s.expect("The place is at that zoom", map_centre() == at_zoom(home, home.zoom + 1));
  s.done();
}

crui::task<> the_bezel_zooms(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  const map_point home = map_centre();
  s.step("Turn the bezel a step back");
  co_await turn(on, -1);
  s.expect("The map is a zoom further out", map_centre() == at_zoom(home, home.zoom - 1));
  s.expect("The map says ZOOM 14", shows(on, "ZOOM 14"));
  s.step("Turn far back, then far forward");
  co_await turn(on, -too_many_turns);
  const int farthest = map_centre().zoom;
  co_await turn(on, too_many_turns);
  const int nearest = map_centre().zoom;
  s.expect("It stops further out", farthest < home.zoom - 1);
  s.expect("And nearer", nearest > home.zoom);
  s.step("Turn back to where it started");
  co_await turn(on, home.zoom - nearest);
  s.expect("The map is where it was", map_centre() == home);
  s.done();
}

crui::task<> the_menu_opens_and_closes(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  co_await crui::sleep(at_rest);
  const picture before = picture_of(on);
  s.step("Hold a finger on the map");
  co_await press_long(on, centre);
  s.expect(
    "The menu is over the map", shows(on, "HERE") && shows(on, "NORTH") && shows(on, "GO HERE")
  );
  s.expect("The screen looks different", differ(picture_of(on), before));
  s.step("Tap beside the keys");
  co_await tap(on, {across / 2, across / 8});
  s.expect("The menu is gone and the map is as it was", same(picture_of(on), before));
  s.step("Open it again and wait");
  co_await press_long(on, centre);
  co_await crui::sleep(menu_closes);
  s.expect("It closed by itself", !shows(on, "HERE") && same(picture_of(on), before));
  s.done();
}

crui::task<> the_names_are_sized(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  const map_point home    = map_centre();
  const map_point further = at_zoom(home, home.zoom - 1);
  s.step("Open the menu and choose 2X");
  co_await in_the_menu(s, on, "2X");
  s.expect("The names are twice as large", map_names_chosen() == map_names::twice);
  s.expect("The tiles come from one zoom further out", map_centre() == further);
  s.step("Choose 1.5X");
  co_await in_the_menu(s, on, "1.5X");
  s.expect("The names are half as large again", map_names_chosen() == map_names::half_again);
  s.expect("From the same zoom", map_centre() == further);
  s.step("Leave the map for the face, and open it again");
  co_await press_long(on, centre);
  const picture chosen = picture_of(on);
  co_await tap(on, {across / 2, across / 8});
  co_await pull_up(on);
  co_await pull_up(on);
  co_await press_the_bezel(on);
  co_await press_long(on, centre);
  s.expect("The size is kept", map_names_chosen() == map_names::half_again);
  s.expect("The menu marks it as before", same(picture_of(on), chosen));
  s.step("Choose 1X");
  co_await tap_on(s, on, "1X");
  s.expect("The names are as the tiles have them", map_names_chosen() == map_names::as_drawn);
  s.expect("The map is at its own zoom again", map_centre() == home);
  s.done();
}

crui::task<> an_edge_swipe_moves_no_map(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  const map_point before = map_centre();
  s.step("Swipe down from the top edge");
  co_await pull_down(on);
  s.expect("The quick settings are over the map", shows(on, "QUICK SETTINGS"));
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The map is back", nav.current() == screen::map);
  s.step("Swipe up twice more, and press the bezel");
  co_await pull_up(on);
  s.expect("The face is shown", shows(on, date.get()));
  co_await pull_up(on);
  s.expect("Then the applications", nav.current() == screen::applications);
  co_await press_the_bezel(on);
  s.expect("The map opens again", nav.current() == screen::map);
  s.expect("Its centre has not moved", map_centre() == before);
  s.done();
}

// A pixel as the display of the watch packs it: five, six and five bits.
constexpr int packed(const auto& colour) {
  constexpr int red_low = 3, green_low = 2, blue_low = 3, red_at = 11, green_at = 5;
  return (colour.red >> red_low) << red_at | (colour.green >> green_low) << green_at |
         colour.blue >> blue_low;
}

// A point of the face that no plate, mark or dot covers, to the right of the place.
constexpr crui::point on_a_tile{across * 3 / 4, across * 5 / 8};

// The colour that the town's tile under a point of the face has there, as `rule` shows it.
int town_under(crui::point at, crui::color_rule rule) {
  const map_point middle = map_centre();
  const std::int64_t x = middle.x + at.x - across / 2, y = middle.y + at.y - across / 2;
  const tile which{
    .zoom = middle.zoom,
    .x    = static_cast<std::int32_t>(x / tile_pixels),
    .y    = static_cast<std::int32_t>(y / tile_pixels),
  };
  return packed(
    rule(town_at(which, static_cast<int>(x % tile_pixels), static_cast<int>(y % tile_pixels)))
  );
}

// Half of the padding of a plate at its left: the ground there, beside the letters.
constexpr int in_the_padding = sig.space._2->raw() / 2;

// The colour of the screen at the left of the text, `over` pixels from where it starts.
int beside(crui::scenario& s, stage on, std::string_view text, int over) {
  const crui::obj label = crui::widget_with_text(on.display, text);
  if (!label) {
    s.expect("The plate is on the screen", false);
    return 0;
  }
  const crui::area where = crui::track<2>{label}.first().where;
  return on.pixel({where.x + over, where.y + where.height / 2});
}

// The piece of rim under the credit, outside its letters.
constexpr crui::point on_the_rim{across / 2, across - 2};

struct plates {
  int time;
  int rim;
  friend bool operator==(const plates&, const plates&) = default;
};
plates plates_now(crui::scenario& s, stage on) {
  // The time of day stands in a row, whose padding is left of it.
  return {.time = beside(s, on, clock.get(), -in_the_padding), .rim = on.pixel(on_the_rim)};
}

crui::task<> dark_turns_the_map_and_back(crui::scenario& s, stage on) {
  co_await open_the_map(s, on);
  co_await crui::sleep(at_rest);
  const int light_ground = packed(*tok.color.map_ground);
  const int dark_ground  = packed(*tok.color.map_ground_dark);
  s.expect("A tile shows the town", on.pixel(on_a_tile) == town_under(on_a_tile, crui::color_kept));
  s.expect("The plates are light", plates_now(s, on) == plates{light_ground, light_ground});
  s.step("Hold a finger on the map and tap DARK");
  co_await in_the_menu(s, on, "DARK");
  s.expect("DARK is chosen and the menu is closed", kept.map_dark.get() && !shows(on, "DARK"));
  s.expect(
    "No tile of the light map is left, and the map says that its tiles have not come",
    on.pixel(on_a_tile) != town_under(on_a_tile, crui::color_kept) && shows(on, "NO TILES YET")
  );
  s.expect("That plate is dark", beside(s, on, "NO TILES YET", in_the_padding) == dark_ground);
  s.step("The platform writes the tiles again");
  on.write_the_tiles();
  co_await crui::sleep(at_rest);
  s.expect(
    "The same pixel of the town, with its lightness turned round",
    on.pixel(on_a_tile) == town_under(on_a_tile, crui::lightness_inverted)
  );
  s.expect(
    "The plates and the rim are dark", plates_now(s, on) == plates{dark_ground, dark_ground}
  );
  s.step("Turn the bezel a step, for the plate of the zoom");
  co_await turn(on, -1);
  s.expect("It is dark too", beside(s, on, "ZOOM 14", in_the_padding) == dark_ground);
  co_await turn(on, 1);
  co_await crui::sleep(at_rest);
  s.step("Tap DARK again, and the platform writes the tiles");
  co_await in_the_menu(s, on, "DARK");
  on.write_the_tiles();
  co_await crui::sleep(at_rest);
  s.expect("DARK is no longer chosen", !kept.map_dark.get());
  s.expect(
    "The tile is light again", on.pixel(on_a_tile) == town_under(on_a_tile, crui::color_kept)
  );
  s.expect("So are the plates", plates_now(s, on) == plates{light_ground, light_ground});
  s.done();
}

constexpr entry journeys[] = {
  {"map_place", "The map shows the place", &the_map_shows_the_place},
  {"map_tiles", "The map says that tiles have not come", &missing_tiles_are_said},
  {"map_drag", "A finger moves the map", &a_finger_moves_the_map},
  {"map_here", "The menu brings the place back", &the_menu_brings_the_place_back},
  {"map_zoom", "The bezel zooms the map", &the_bezel_zooms},
  {"map_menu", "The menu of the map opens and closes", &the_menu_opens_and_closes},
  {"map_names", "The wearer chooses the size of the street names", &the_names_are_sized},
  {"map_dark", "DARK turns the map and all on it dark", &dark_turns_the_map_and_back},
  {"map_edges", "A swipe from an edge moves no map", &an_edge_swipe_moves_no_map},
};

}  // namespace

std::span<const entry> map_scenarios() { return journeys; }

}  // namespace watch::scenarios
