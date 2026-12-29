// A crui::group, crui::row or crui::column inside a widget that is pressed for itself hands the press to
// it, unless it says that it keeps it.
#include <crui/crui.hpp>
#include <crui/pointer.hpp>

#include "check.hpp"

#include <cstdio>

namespace {

using namespace crui::units;

int tile_clicks  = 0;
int card_clicks  = 0;
int inner_clicks = 0;

constexpr auto ui = crui::column(
  {.size = {320 * px, 480 * px}},
  crui::button(
    {.size = {300 * px, 60 * px}, .on_clicked = [] { ++tile_clicks; }},
    crui::group({.size = {crui::size_content, crui::size_content}}, crui::label({.id = "name", .text = "Name"}))
  ),
  crui::group(
    {.size = {300 * px, 60 * px}, .on_clicked = [] { ++card_clicks; }},
    crui::row(crui::column(crui::label({.id = "deep", .text = "Deep"})))
  ),
  crui::button(
    {.size = {300 * px, 60 * px}, .on_clicked = [] { ++tile_clicks; }},
    crui::group({.id = "named"}, crui::label({.id = "in_named", .text = "Named"}))
  ),
  crui::button(
    {.size = {300 * px, 60 * px}, .on_clicked = [] { ++tile_clicks; }},
    crui::group({.clickable = true}, crui::label({.id = "in_clickable", .text = "Kept"}))
  ),
  crui::button(
    {.size = {300 * px, 60 * px}, .on_clicked = [] { ++tile_clicks; }},
    crui::group({.scroll_dir = "ver"}, crui::label({.id = "in_scrolled", .text = "Scrolled"}))
  ),
  crui::button(
    {.size = {300 * px, 60 * px}, .on_clicked = [] { ++tile_clicks; }},
    crui::group({.size = {200 * px, 48 * px}, .on_clicked = [] { ++inner_clicks; }}, crui::label({.id = "in_handled", .text = "Handled"}))
  ),
  crui::group({.size = {300 * px, 60 * px}}, crui::group(crui::label({.id = "free", .text = "Free"})))
);

constinit crui::frame<320, 480> frame;

crui::point middle(crui::obj widget) {
  lv_area_t at;
  lv_obj_get_coords(widget.raw(), &at);
  return {(at.x1 + at.x2) / 2, (at.y1 + at.y2) / 2};
}

void tap(crui::application& app, crui::pointer<>& finger, crui::obj on) {
  check(finger.press(middle(on)) && finger.release());
  app.step();
}

bool box_is_clickable(crui::obj label) { return lv_obj_is_clickable(lv_obj_get_parent(label.raw())); }

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  auto root = crui::mount<ui>(display.screen());
  if (!root) return 1;
  app.advance(40 * ms), app.step();
  crui::pointer finger{display};

  // The box around a button's text hands the press to the button.
  tap(app, finger, root->get<"name">());
  check(tile_clicks == 1);
  check(!box_is_clickable(root->get<"name">()));

  // So does every box between a widget with a handler of a click and what is pressed.
  tap(app, finger, root->get<"deep">());
  check(card_clicks == 1);

  // A box that says that it keeps the press keeps it: an id, .clickable, a scroll property.
  tile_clicks = 0;
  tap(app, finger, root->get<"in_named">());
  tap(app, finger, root->get<"in_clickable">());
  tap(app, finger, root->get<"in_scrolled">());
  check(tile_clicks == 0);
  check(box_is_clickable(root->get<"in_named">()) && box_is_clickable(root->get<"in_clickable">()));
  check(box_is_clickable(root->get<"in_scrolled">()));

  // A box with a handler of its own is pressed for itself.
  tap(app, finger, root->get<"in_handled">());
  check(inner_clicks == 1 && tile_clicks == 0);

  // A box in nothing that is pressed is as LVGL makes it: a list of texts in it scrolls under the finger.
  check(box_is_clickable(root->get<"free">()));

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
