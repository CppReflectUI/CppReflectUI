// crui::keeper: settings read from a store at the start and written after they rest. A restart is a new struct
// of settings and a new keeper over the same store.
#include <crui/crui.hpp>
#include <crui/keep.hpp>

#include "check.hpp"

#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <string>

namespace {

using namespace crui::units;

enum class mode : std::uint8_t { day = 3, dark = 7 };
struct minutes {
  int value;
};

struct settings {
  crui::state_between<crui::counter, 0, 100> volume{crui::counter{40}};
  crui::state_between<minutes, -5, 5> ahead{minutes{0}};
  crui::state<bool> muted{false};
  crui::state<mode> shows{mode::day};
};

// A store in memory that counts what is written and can refuse.
struct memory {
  std::map<std::string, std::int32_t> numbers{};
  int writes = 0;
  bool full = false;

  std::optional<std::int32_t> read(const char* key) {
    const auto found = numbers.find(key);
    return found == numbers.end() ? std::nullopt : std::optional{found->second};
  }
  bool write(const char* key, std::int32_t number) {
    if (full) return false;
    ++writes;
    numbers[key] = number;
    return true;
  }
};
static_assert(crui::kept_store<memory> && !crui::kept_store<int>);

constexpr int width = 100, height = 40;
constexpr int rest_ms = 200;
constexpr int step_ms = 10;
std::uint32_t now_ms = 0;
crui::duration now() { return crui::duration{now_ms}; }

void pass(crui::application& app, int ms) {
  for (int gone = 0; gone < ms; gone += step_ms) {
    now_ms += step_ms;
    app.step();
  }
}

void every_kind_comes_back_after_a_restart(crui::application& app) {
  memory store;
  {
    settings set;
    crui::keeper keeps{store, set, {.rest = rest_ms * ms}};
    check(set.volume.get().value == 40 && store.writes == 0);  // nothing kept: the defaults, and nothing written
    set.volume = crui::counter{65};
    set.ahead = minutes{-3};
    set.muted = true;
    set.shows = mode::dark;
    pass(app, 2 * rest_ms);
    check(store.writes == 4);
  }
  settings again;
  crui::keeper keeps{store, again};
  check(again.volume.get().value == 65 && again.ahead.get().value == -3);
  check(again.muted.get() && again.shows.get() == mode::dark);
  check(store.writes == 4);  // reading writes nothing
}

void a_value_that_moves_is_written_once_when_it_rests(crui::application& app) {
  memory store;
  settings set;
  crui::keeper keeps{store, set, {.rest = rest_ms * ms}};
  for (int v = 41; v <= 90; ++v) {
    set.volume = crui::counter{v};
    pass(app, rest_ms / 2);
  }
  check(store.writes == 0);
  pass(app, rest_ms);
  check(store.writes == 1 && store.numbers["volume"] == 90);
  set.volume = crui::counter{10};
  set.volume = crui::counter{90};  // back before it rested: the store has it
  pass(app, 2 * rest_ms);
  check(store.writes == 1);
  set.volume = crui::counter{40};  // the default is a value like any other once something else was kept
  pass(app, 2 * rest_ms);
  check(store.writes == 2 && store.numbers["volume"] == 40);
}

void a_number_the_setting_may_not_hold_is_not_taken(crui::application& app) {
  memory store;
  store.numbers = {{"volume", 101}, {"ahead", -6}, {"muted", 2}, {"shows", 0}};
  settings set;
  crui::keeper keeps{store, set, {.rest = rest_ms * ms}};
  check(set.volume.get().value == 40 && set.ahead.get().value == 0);
  check(!set.muted.get() && set.shows.get() == mode::day);
  set.volume = crui::counter{100};
  pass(app, 2 * rest_ms);
  check(store.numbers["volume"] == 100 && store.numbers["ahead"] == -6);

  store.numbers = {{"volume", 0}, {"ahead", -5}, {"muted", 1}, {"shows", 3}};  // the ends belong to the range
  settings ends;
  crui::keeper keeps_ends{store, ends};
  check(ends.volume.get().value == 0 && ends.ahead.get().value == -5 && ends.muted.get());
}

void what_a_store_refused_is_written_after_the_next_change(crui::application& app) {
  memory store;
  settings set;
  crui::keeper keeps{store, set, {.rest = rest_ms * ms}};
  store.full = true;
  set.volume = crui::counter{70};
  check(!keeps.save());
  store.full = false;
  pass(app, 2 * rest_ms);  // the change still waits for its rest
  check(store.numbers["volume"] == 70 && keeps.save() && store.writes == 1);
  store.full = true;
  set.volume = crui::counter{71};
  pass(app, 2 * rest_ms);
  store.full = false;
  pass(app, 3 * rest_ms);
  check(store.numbers["volume"] == 70);  // nothing changed, so nothing is tried: the store is left alone
  set.muted = true;
  pass(app, 2 * rest_ms);
  check(store.numbers["volume"] == 71 && store.numbers["muted"] == 1);
}

void the_end_of_the_keeper_writes_what_waits_and_stops_following(crui::application& app) {
  memory store;
  settings set;
  {
    crui::keeper keeps{store, set, {.rest = rest_ms * ms}};
    set.volume = crui::counter{12};
  }
  check(store.writes == 1 && store.numbers["volume"] == 12);
  set.volume = crui::counter{13};
  pass(app, 2 * rest_ms);
  check(store.writes == 1);
}

constinit settings shown;
constexpr auto ui = crui::label({.id = "it", .text = crui::bind(shown.volume, "{}")});

void a_widget_follows_a_setting_as_any_state() {
  memory store;
  store.numbers = {{"volume", 77}};
  crui::keeper keeps{store, shown};
  auto root = crui::mount<ui>(crui::obj{lv_screen_active()});
  check(root.has_value() && std::strcmp(lv_label_get_text((*root)->get<"it">().raw()), "77") == 0);
}

int outside() {
  crui::application app;
  memory store;
  settings set;
  crui::keeper keeps{store, set};
  set.volume = crui::counter{101};
  keeps.save();
  return 0;
}

}  // namespace

int main(int argc, char**) {
  if (argc > 1) return outside();
  crui::application app{{.clock = &now}};
  every_kind_comes_back_after_a_restart(app);
  a_value_that_moves_is_written_once_when_it_rests(app);
  a_number_the_setting_may_not_hold_is_not_taken(app);
  what_a_store_refused_is_written_after_the_next_change(app);
  the_end_of_the_keeper_writes_what_waits_and_stops_following(app);
  static crui::frame<width, height> frame;
  crui::display display{app, frame};
  a_widget_follows_a_setting_as_any_state();
  return failures;
}
