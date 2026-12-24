// crui::for_each and crui::for_each_field: the compiler writes the repeated widgets.

#include <crui/list.hpp>
#include <crui/crui.hpp>
#include <crui/repeat.hpp>

#include "check.hpp"

#include <array>
#include <cstring>

namespace {

using namespace crui::units;

enum class subpage { none, print, scan, copy, usb };
constinit crui::state<subpage> active{subpage::none};

struct icons {
  static constexpr char print[] = "P";
  static constexpr char scan[] = "S";
  static constexpr char copy[] = "C";
  static constexpr char usb[] = "U";
};

//! [tile]
constexpr auto tile = []<subpage Page> {
  return crui::button({.ext_click_area = 24, .on_clicked = [] { active = Page; }})[
      crui::label({.text = crui::like<Page, icons>}), crui::label({.text = crui::name_of<Page>})];
};
constexpr auto home = crui::row[crui::for_each<subpage, crui::but<subpage::none>>(tile)];
//! [tile]

constexpr auto framed = crui::column[crui::label({.text = "header"}),
                                   crui::for_each<subpage, crui::but<subpage::none, subpage::usb>>(tile),
                                   crui::label({.text = "footer"})];

struct job {
  int ignored;
  [[=crui::caption{"queue.owner"}]] const char* owner;
  [[=crui::caption{"queue.pages"}]] crui::counter pages;
};
constexpr job sample{0, "info@example.com", crui::counter{6}};

constexpr auto lines = crui::column[crui::for_each_field<job>([]<crui::field F> {
  return crui::row[crui::label({.text = F.caption}), crui::label({.text = crui::name_of<subpage::scan>})];
})];

struct tube {
  const char* name;
  int level;
};
constexpr tube tubes[] = {{"yellow", 90}, {"cyan", 50}, {"black", 10}};
constexpr auto gauges = crui::row[crui::for_each<tubes>([]<const auto& T> {
  return crui::label({.text = T.name});
})];

// A structural record is a template argument of its own, in a std::array too.
struct level {
  int percent;
};
constexpr std::array<level, 2> levels{{{90}, {50}}};
constexpr auto bars = crui::row[crui::for_each<levels>([]<level L> {
  return crui::bar({.range = {0, 100}, .value = {L.percent, false}});
})];

// The lines of a row of crui::each: bindings to the row's fields.
struct line_id {
  int value;
};
struct entry {
  line_id id;
  [[=crui::caption{"queue.owner"}]] const char* owner;
  [[=crui::caption{"queue.pages"}]] crui::counter pages;
};
constinit crui::list<entry, 2> entries;
constexpr auto entry_lines = crui::column[crui::each(entries, &entry::id)[
    crui::column[crui::for_each_field<entry>([]<crui::field F> {
      return crui::row[crui::label({.text = F.caption}), crui::label({.text = F.text()})];
    })]]];

static_assert(std::string_view{crui::name_of<subpage::print>} == "print");
static_assert(std::string_view{crui::like<subpage::copy, icons>} == "C");

std::uint32_t count(crui::obj o) { return lv_obj_get_child_count(o.raw()); }
lv_obj_t* kid(crui::obj o, std::int32_t i) { return lv_obj_get_child(o.raw(), i); }

void tiles_are_children_of_the_row(crui::obj screen) {
  auto m = crui::mount<home>(screen);
  check(m.has_value());
  check(count(m->root()) == 4);
  check(std::strcmp(lv_label_get_text(lv_obj_get_child(kid(m->root(), 0), 0)), "P") == 0);
  check(std::strcmp(lv_label_get_text(lv_obj_get_child(kid(m->root(), 3), 1)), "usb") == 0);
}

void a_click_sets_the_tiles_enumerator(crui::obj screen) {
  auto m = crui::mount<home>(screen);
  const subpage order[] = {subpage::print, subpage::scan, subpage::copy, subpage::usb};
  for (std::int32_t i = 0; i < 4; ++i) {
    lv_obj_send_event(kid(m->root(), i), LV_EVENT_CLICKED, nullptr);
    check(active.get() == order[i]);
  }
}

void siblings_keep_their_places(crui::obj screen) {
  auto m = crui::mount<framed>(screen);
  check(count(m->root()) == 5);
  check(std::strcmp(lv_label_get_text(kid(m->root(), 0)), "header") == 0);
  check(std::strcmp(lv_label_get_text(kid(m->root(), 4)), "footer") == 0);
  check(std::strcmp(lv_label_get_text(lv_obj_get_child(kid(m->root(), 3), 1)), "copy") == 0);
}

void captioned_members_only(crui::obj screen) {
  auto m = crui::mount<lines>(screen);
  check(count(m->root()) == 2);
  check(std::strcmp(lv_label_get_text(lv_obj_get_child(kid(m->root(), 0), 0)), "queue.owner") == 0);
  check(std::strcmp(lv_label_get_text(lv_obj_get_child(kid(m->root(), 1), 0)), "queue.pages") == 0);
}

void records_give_values(crui::obj screen) {
  auto m = crui::mount<gauges>(screen);
  check(count(m->root()) == 3);
  check(std::strcmp(lv_label_get_text(kid(m->root(), 0)), "yellow") == 0);
  check(std::strcmp(lv_label_get_text(kid(m->root(), 2)), "black") == 0);
}

void structural_records_and_bindings_in_rows(crui::obj screen) {
  auto b = crui::mount<bars>(screen);
  check(count(b->root()) == 2 && lv_bar_get_value(kid(b->root(), 1)) == 50);
  auto m = crui::mount<entry_lines>(screen);
  check(entries.push_back({{1}, "info@example.com", crui::counter{6}}).has_value());
  lv_obj_t* details = kid(m->root(), 0);
  check(lv_obj_get_child_count(details) == 2);
  check(std::strcmp(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(details, 0), 1)), "info@example.com") == 0);
  check(std::strcmp(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(details, 1), 1)), "6") == 0);
}

}  // namespace

int main() {
  lv_init();
  lv_test_display_create(320, 240);
  auto screen = crui::screen_active();
  tiles_are_children_of_the_row(screen);
  a_click_sets_the_tiles_enumerator(screen);
  siblings_keep_their_places(screen);
  captioned_members_only(screen);
  records_give_values(screen);
  structural_records_and_bindings_in_rows(screen);
  return failures;
}
