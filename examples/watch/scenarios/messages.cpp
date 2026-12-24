// A message: the list the phone keeps, one that arrives over the open screen, the list's end and the
// mute. The phone's part, a message that arrives or is cleared, is played by the scenario.

#include "scenarios.hpp"

#include "../messages.hpp"
#include "../screens/apps.hpp"
#include "../screens/pages.hpp"

#include <cstdint>

namespace watch::scenarios {

namespace {

constexpr message_id mail_id{40};
constexpr const char* mail_title = "Zażółć gęślą jaźń i jeszcze raz";
constexpr message letter{
  mail_id,
  "EMAIL",
  "The weekly letter",
  "Seven walks for the winter, a new map of the hills, and the hut that opens again. "
  "Read on for the trains, the last places on the bus and the photographs of last month."
};
// The mute's tile, the right one of the row above the middle of the face.
constexpr int to_a_tile = (sig.space._3->raw() + tok.size.target->raw()) / 2;
constexpr crui::point mute_tile{across / 2 + 2 * to_a_tile, across / 2 - to_a_tile};
// A drag over the face that goes on past the end of a message's page: three reads' way each read.
constexpr int long_way = 3;

crui::task<> a_message_is_dismissed(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on, alerts);
  s.step("Tap ALERTS");
  co_await tap(on, centre);
  s.expect("The messages of the phone are listed", shows(on, "NOTIFICATIONS"));
  s.expect("The second is the calendar's", shows(on, "REVIEW"));
  const message_id second = messages[1].id;
  s.step("Tap the second message");
  co_await tap_on(s, on, "REVIEW");
  s.expect("It is open", shows(on, "DISMISS") && shows(on, "REVIEW"));
  s.step("Tap DISMISS");
  co_await tap_on(s, on, "DISMISS");
  s.expect("The list is back", shows(on, "NOTIFICATIONS"));
  s.expect("The message is gone", !shows(on, "REVIEW") && !place_of(second));
  s.expect("The other two are still listed", messages.size() == 2);
  const auto told = take_a_dismissal();
  s.expect("The phone is told of that one", told && told->value == second.value);
  s.expect("And told once", !take_a_dismissal());
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The watch shows the applications", nav.current() == screen::applications);
  s.done();
}

crui::task<> a_message_arrives(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("A mail arrives");
  receive(
    {mail_id,
     "EMAIL",
     "Zażółć gęślą jaźń i jeszcze raz",
     "Dzień dobry, spotkanie przesunięte na jutro na 9:30. Czy pasuje? Pozdrawiam..."},
    true
  );
  co_await crui::sleep(settled);
  s.expect("It is shown over the face", shows(on, "EMAIL") && shows(on, mail_title));
  s.expect("It can be closed", shows(on, "CLOSE"));
  s.expect("It is first in the list", messages[0].id.value == mail_id.value);
  s.step("Put it away");
  put_message_away();
  co_await crui::sleep(settled);
  s.expect("The face is back", shows(on, date.get()) && !shows(on, "CLOSE"));
  const std::size_t rows = messages.size();
  s.step("The phone writes the mail anew");
  receive(
    {mail_id,
     "EMAIL",
     "Zażółć gęślą jaźń i jeszcze raz",
     "Dzień dobry, spotkanie przesunięte na jutro. Czy pasuje? Pozdrawiam i do zobaczenia."},
    true
  );
  co_await crui::sleep(settled);
  s.expect("It is shown again", shows(on, "CLOSE"));
  s.expect("And is still one row of the list", messages.size() == rows);
  s.step("Drag far up and down, past both ends of the message");
  crui::track time{crui::widget_with_text(on.display, clock.get())};
  for (const int way : {-1, 1, -1, 1, 1})
    co_await drag(on, {.from = centre, .down_by = way * long_way});
  s.expect("The screen around the message did not move", time.still());
  s.step("Swipe up from the bottom edge");
  co_await pull_up(on);
  s.expect("The face is back", shows(on, date.get()));
  s.done();
}

crui::task<> the_list_keeps_the_newest(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  const message_id open = messages[0].id;
  s.step("Open the newest message");
  open_message(open);
  co_await crui::sleep(settled);
  s.expect("It is open", shows(on, "DISMISS"));
  s.step("The phone clears it");
  clear_message(open);
  co_await crui::sleep(settled);
  s.expect("The screen it was opened from is back", shows(on, date.get()));
  s.expect("It is off the list", !place_of(open));
  s.step("Fill the list to eight");
  const message_id oldest = messages[messages.size() - 1].id;
  for (std::uint32_t id = 100; messages.size() < most_messages; ++id)
    receive({message_id{id}, "NEWS", "ONE MORE", ""}, false);
  s.expect("All eight are kept", place_of(oldest).has_value());
  s.expect("A message that only joins the list covers nothing", shows(on, date.get()));
  s.step("A ninth arrives");
  receive({message_id{99}, "NEWS", "THE NINTH", ""}, false);
  s.expect("The oldest is pushed out", messages.size() == most_messages && !place_of(oldest));
  s.done();
}

crui::task<> the_mute_keeps_it_silent(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  take_a_chime();
  s.step("A message arrives");
  receive({message_id{200}, "NEWS", "A CHIME", ""}, true);
  s.expect("It asks for one chime", take_a_chime() && !take_a_chime());
  s.step("Put it away, swipe down and tap MUTE");
  put_message_away();
  co_await crui::sleep(settled);
  co_await pull_down(on);
  co_await tap(on, mute_tile);
  s.expect("The watch is muted", kept.muted.get());
  s.step("Another message arrives");
  receive({message_id{201}, "NEWS", "NO CHIME", ""}, true);
  s.expect("It asks for no chime", !take_a_chime());
  s.expect("And nothing rings", !rings_now());
  put_message_away();
  co_await crui::sleep(settled);
  s.step("Switch the mute off");
  kept.muted = false;
  s.expect("Nothing rings", !rings_now());
  s.done();
}

crui::task<> the_way_back_past_a_message(crui::scenario& s, stage on) {
  co_await open_the_launcher(s, on);
  s.step("A mail arrives over the applications");
  receive({mail_id, "EMAIL", "Hello", "See you at ten."}, true);
  co_await crui::sleep(settled);
  s.expect("It can be closed", shows(on, "CLOSE"));
  s.step("Look at the quick settings and go back");
  co_await pull_down(on);
  s.expect("The quick settings are open", nav.current() == screen::quick_settings);
  co_await pull_up(on);
  s.expect("The mail is back", shows(on, "CLOSE"));
  s.step("Tap CLOSE");
  co_await tap_on(s, on, "CLOSE");
  s.expect("The applications are back", nav.current() == screen::applications);
  s.step("Swipe down from the top edge, the way back from the applications");
  co_await pull_down(on);
  s.expect("The closed mail does not come back", !shows(on, "CLOSE"));
  s.expect("The face is on the screen", shows(on, date.get()));
  s.done();
}

crui::task<> the_torch_under_a_message(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("Light the torch");
  nav.go(screen::torch);
  co_await crui::sleep(settled);
  s.expect("The torch is lit", torch_on.get());
  s.step("A mail arrives");
  receive({mail_id, "EMAIL", "Hello", "See you at ten."}, true);
  co_await crui::sleep(settled);
  s.expect("The mail is on the screen", shows(on, "CLOSE"));
  s.expect("The torch is still lit", torch_on.get());
  s.step("Tap CLOSE");
  co_await tap_on(s, on, "CLOSE");
  s.expect("The torch is back, lit", nav.current() == screen::torch && torch_on.get());
  s.step("Tap the torch, which puts it out");
  co_await tap(on, centre);
  s.expect("The torch is out", !torch_on.get() && shows(on, "TAP FOR LIGHT"));
  s.step("Another mail arrives, and a swipe up from the bottom edge puts it away");
  receive({mail_id, "EMAIL", "Hello again", "Or at eleven."}, true);
  co_await crui::sleep(settled);
  s.expect("The mail is on the screen", shows(on, "CLOSE"));
  co_await pull_up(on);
  s.expect("The torch is back, still out", shows(on, "TAP FOR LIGHT") && !torch_on.get());
  s.step("Light it again and swipe up from the bottom edge");
  co_await tap(on, centre);
  s.expect("The torch is lit", torch_on.get());
  co_await pull_up(on);
  s.expect("The face is on the screen", shows(on, date.get()));
  s.expect("The torch went out", !torch_on.get());
  s.done();
}

crui::area place_on(stage on, std::string_view text) {
  return crui::track<2>{crui::widget_with_text(on.display, text)}.first().where;
}

// Whether the title stands in full below the time of day, as a message that was just opened shows it.
bool starts_at_its_title(stage on) {
  const crui::area time = place_on(on, clock.get());
  return place_on(on, letter.title).y >= time.y + time.height;
}

crui::task<> a_long_message_is_read(crui::scenario& s, stage on) {
  co_await start_at_the_face(s, on);
  s.step("A message longer than the screen arrives");
  receive(letter, true);
  co_await crui::sleep(settled);
  s.expect("It is shown from its title", shows(on, letter.title) && starts_at_its_title(on));
  s.step("Put it away, open another from the list, and the long one arrives again");
  put_message_away();
  co_await crui::sleep(settled);
  open_message(messages[1].id);
  co_await crui::sleep(settled);
  co_await tap(on, centre);
  receive(letter, true);
  co_await crui::sleep(settled);
  s.expect("It is shown from its title again", shows(on, letter.title) && starts_at_its_title(on));
  s.step("Put it away, look at the player from the face, and the message arrives again");
  put_message_away();
  set_music({.title = "SLOW RIVER", .artist = "", .played = {}, .length = {}, .playing = true});
  co_await crui::sleep(settled);
  co_await press_the_bezel(on);
  co_await pull_up(on);
  receive(letter, true);
  co_await crui::sleep(settled);
  s.expect("It is shown from its title then too", starts_at_its_title(on));
  s.step("Drag it up to its end");
  for (int i = 0; i < 2; ++i) co_await drag(on, {.from = centre, .down_by = -long_way});
  s.expect("Its answers are in sight", place_on(on, "CLOSE").y < across);
  const crui::area time = place_on(on, clock.get()), title = place_on(on, letter.title);
  s.expect(
    "Nothing of it shows beside the time",
    time.y <= 0 && time.x <= title.x && time.width >= title.width
  );
  s.done();
}

constexpr entry journeys[] = {
  {"message_dismiss", "The wearer dismisses a message", &a_message_is_dismissed},
  {"message_arrives", "A message arrives over the open screen", &a_message_arrives},
  {"message_list", "The list keeps the newest eight", &the_list_keeps_the_newest},
  {"message_mute", "The mute keeps the watch silent", &the_mute_keeps_it_silent},
  {"message_way_back", "The way back past a message", &the_way_back_past_a_message},
  {"message_long", "A message longer than the screen", &a_long_message_is_read},
  {"message_over_torch", "A message over the torch", &the_torch_under_a_message},
};

}  // namespace

std::span<const entry> message_scenarios() { return journeys; }

}  // namespace watch::scenarios
