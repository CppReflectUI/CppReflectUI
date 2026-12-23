// The table of what LVGL's own theme gives each widget (crui/detail/lvgl_look.hpp) says what a running LVGL does.
// When a version of LVGL says something else, the test prints the whole table to put there.
#include <crui/crui.hpp>
#include <crui/detail/lvgl_look.hpp>

#include "check.hpp"

#include <cstdio>
#include <span>
#include <string_view>
#include <vector>

namespace {

using crui::detail::lvgl_look_row;

struct part_kind {
  const char* kind;
  lv_obj_t* (*create)(lv_obj_t*);
  lv_part_t part = LV_PART_MAIN;
  std::string_view part_text = "LV_PART_MAIN";
};

lv_obj_t* open_list(lv_obj_t* parent) {
  lv_obj_t* dropdown = lv_dropdown_create(parent);
  lv_dropdown_open(dropdown);
  return lv_dropdown_get_list(dropdown);
}

constexpr part_kind kinds[] = {
    {"obj", lv_obj_create},
    {"button", lv_button_create},
    {"label", lv_label_create},
    {"arclabel", lv_arclabel_create},
    {"arc", lv_arc_create},
    {"bar", lv_bar_create},
    {"slider", lv_slider_create},
    {"switch", lv_switch_create},
    {"checkbox", lv_checkbox_create},
    {"checkbox", lv_checkbox_create, LV_PART_INDICATOR, "LV_PART_INDICATOR"},
    {"dropdown", lv_dropdown_create},
    {"dropdown", lv_dropdown_create, LV_PART_INDICATOR, "LV_PART_INDICATOR"},
    {"dropdownlist", open_list},
    {"dropdownlist", open_list, LV_PART_SELECTED, "LV_PART_SELECTED"},
    {"roller", lv_roller_create},
    {"roller", lv_roller_create, LV_PART_SELECTED, "LV_PART_SELECTED"},
    {"textarea", lv_textarea_create},
    {"textarea", lv_textarea_create, LV_PART_CURSOR, "LV_PART_CURSOR"},
    {"textarea", lv_textarea_create, LV_PART_TEXTAREA_PLACEHOLDER, "LV_PART_TEXTAREA_PLACEHOLDER"},
    {"spinbox", lv_spinbox_create},
    {"spinbox", lv_spinbox_create, LV_PART_CURSOR, "LV_PART_CURSOR"},
    {"table", lv_table_create},
    {"keyboard", lv_keyboard_create},
    {"buttonmatrix", lv_buttonmatrix_create},
    {"calendar", lv_calendar_create},
    {"image", lv_image_create},
    {"canvas", lv_canvas_create},
    {"chart", lv_chart_create},
    {"led", lv_led_create},
    {"line", lv_line_create},
    {"msgbox", lv_msgbox_create},
    {"scale", lv_scale_create},
    {"spangroup", lv_spangroup_create},
    {"spinner", lv_spinner_create},
    {"tabview", lv_tabview_create},
    {"tileview", lv_tileview_create},
};

struct state_kind {
  lv_state_t bits;
  std::string_view text;
};
constexpr state_kind states[] = {
    {LV_STATE_ALT, "LV_STATE_ALT"},
    {LV_STATE_CHECKED, "LV_STATE_CHECKED"},
    {LV_STATE_FOCUSED, "LV_STATE_FOCUSED"},
    {LV_STATE_FOCUS_KEY, "LV_STATE_FOCUS_KEY"},
    {LV_STATE_EDITED, "LV_STATE_EDITED"},
    {LV_STATE_HOVERED, "LV_STATE_HOVERED"},
    {LV_STATE_PRESSED, "LV_STATE_PRESSED"},
    {LV_STATE_SCROLLED, "LV_STATE_SCROLLED"},
};

// Values that LVGL's theme gives nothing: what a widget still shows was not set by the theme.
constexpr lv_color_t marked{.blue = 0xf1, .green = 0x01, .red = 0xf1};
constexpr int marked_opa = 77;

int bits(lv_color_t c) { return c.red << 16 | c.green << 8 | c.blue; }

struct expected_row {
  lvgl_look_row row;
  std::string_view part_text, state_text;
};

int unless(int value, int mark) { return value == mark ? -1 : value; }

lvgl_look_row at_rest(const part_kind& k, lv_obj_t* o) {
  const int opa = lv_obj_get_style_bg_opa(o, k.part);
  return {k.kind,
          static_cast<lv_style_selector_t>(k.part),
          LV_STATE_DEFAULT,
          unless(bits(lv_obj_get_style_text_color(o, k.part)), bits(marked)),
          opa == 0 ? -1 : bits(lv_obj_get_style_bg_color(o, k.part)),
          unless(opa, 0),
          unless(lv_obj_get_style_recolor_opa(o, k.part), 0)};
}

// `o` has the marked values in the default state, as styles of its own.
lvgl_look_row in_state(const part_kind& k, lv_obj_t* o, lv_state_t state) {
  lv_obj_add_state(o, state);
  const lvgl_look_row row{k.kind,
                          static_cast<lv_style_selector_t>(k.part),
                          static_cast<lv_style_selector_t>(state),
                          unless(bits(lv_obj_get_style_text_color(o, k.part)), bits(marked)),
                          unless(bits(lv_obj_get_style_bg_color(o, k.part)), bits(marked)),
                          unless(lv_obj_get_style_bg_opa(o, k.part), marked_opa),
                          unless(lv_obj_get_style_recolor_opa(o, k.part), marked_opa)};
  lv_obj_remove_state(o, state);
  return row;
}

bool says_nothing(const lvgl_look_row& r) { return r.text == -1 && r.ground == -1 && r.opa == -1 && r.shade == -1; }

void read(std::vector<expected_row>& out, const part_kind& k, lv_obj_t* o) {
  if (k.part != LV_PART_MAIN) lv_obj_set_style_text_color(o, marked, LV_PART_MAIN);  // a part takes it from there
  lv_obj_remove_state(o, LV_STATE_ANY);
  if (const lvgl_look_row rest = at_rest(k, o); !says_nothing(rest)) out.push_back({rest, k.part_text, "LV_STATE_DEFAULT"});
  lv_obj_set_style_text_color(o, marked, k.part);
  lv_obj_set_style_bg_color(o, marked, k.part);
  lv_obj_set_style_bg_opa(o, marked_opa, k.part);
  lv_obj_set_style_recolor_opa(o, marked_opa, k.part);
  for (const state_kind& s : states)
    if (const lvgl_look_row row = in_state(k, o, s.bits); !says_nothing(row)) out.push_back({row, k.part_text, s.text});
}

std::vector<expected_row> read_all(lv_obj_t* screen) {
  std::vector<expected_row> out;
  const lvgl_look_row ground = at_rest({"screen", nullptr}, screen);
  out.push_back({ground, "LV_PART_MAIN", "LV_STATE_DEFAULT"});
  lv_obj_set_style_text_color(screen, marked, LV_PART_MAIN);
  for (const part_kind& k : kinds) read(out, k, k.create(screen));
  return out;
}

bool same(const lvgl_look_row& a, const lvgl_look_row& b) {
  return std::string_view{a.kind} == b.kind && a.part == b.part && a.state == b.state && a.text == b.text && a.ground == b.ground && a.opa == b.opa &&
         a.shade == b.shade;
}

void print_colour(int c) { c < 0 ? std::printf("-1") : std::printf("0x%06x", static_cast<unsigned>(c)); }

void print(const expected_row& e) {
  std::printf("    {\"%s\", %s, %s, ", e.row.kind, e.part_text.data(), e.state_text.data());
  print_colour(e.row.text);
  std::printf(", ");
  print_colour(e.row.ground);
  std::printf(", %d, %d},\n", e.row.opa, e.row.shade);
}

constinit crui::frame<320, 240> frame;

}  // namespace

int main() {
  crui::application app;
  crui::display display{app, frame};
  const auto expected = read_all(display.screen().raw());
  const std::span<const lvgl_look_row> table = crui::detail::lvgl_look_rows;
  bool equal = table.size() == expected.size();
  for (std::size_t i = 0; equal && i < table.size(); ++i) equal = same(table[i], expected[i].row);
  if (!equal) {
    std::printf("the rows of lvgl_look_rows for this LVGL:\n");
    for (const expected_row& e : expected) print(e);
  }
  check(equal);
  return failures;
}
