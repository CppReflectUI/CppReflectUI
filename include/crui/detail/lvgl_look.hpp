#pragma once

// What LVGL's own theme gives each widget, for the check that every text can be read: the text, the ground and the
// tint of a widget or of a part of it. LVGL sets them in C while the program runs, so the compiler cannot read
// them. tests/lvgl_look.cpp compares this table with a running LVGL and prints the rows it expects.

#include <lvgl/lvgl.h>

namespace crui::detail {

// The colours crui::display starts LVGL's theme with. White on LVGL's own blue, #2196f3, is a contrast of 3.1.
inline constexpr lv_color_t lvgl_primary{.blue = 0xc0, .green = 0x65, .red = 0x15};
inline constexpr lv_color_t lvgl_secondary{.blue = 0x28, .green = 0x28, .red = 0xc6};

// -1: LVGL's theme does not set it there.
struct lvgl_look_row {
  // "screen", or the name of a widget. No std::string_view: the length of each would be counted in every file.
  const char* kind;
  lv_style_selector_t part;
  lv_style_selector_t state;
  int text;
  int ground;
  int opa;
  int shade;
};

inline constexpr lvgl_look_row lvgl_look_rows[] = {
    {"screen", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xf5f5f5, 255, -1},
    {"obj", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"button", LV_PART_MAIN, LV_STATE_DEFAULT, 0xffffff, 0x1565c0, 255, -1},
    {"button", LV_PART_MAIN, LV_STATE_CHECKED, 0xffffff, 0xc62828, 255, -1},
    {"button", LV_PART_MAIN, LV_STATE_PRESSED, -1, -1, -1, 35},
    {"bar", LV_PART_MAIN, LV_STATE_DEFAULT, 0x1565c0, 0x1565c0, 51, -1},
    {"slider", LV_PART_MAIN, LV_STATE_DEFAULT, 0x1565c0, 0x1565c0, 51, -1},
    {"switch", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xe0e0e0, 255, -1},
    {"checkbox", LV_PART_INDICATOR, LV_STATE_DEFAULT, 0xffffff, 0xffffff, 255, -1},
    {"checkbox", LV_PART_INDICATOR, LV_STATE_CHECKED, 0xffffff, 0x1565c0, 255, -1},
    {"checkbox", LV_PART_INDICATOR, LV_STATE_PRESSED, -1, -1, -1, 35},
    {"dropdown", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"dropdown", LV_PART_MAIN, LV_STATE_PRESSED, -1, -1, -1, 35},
    {"dropdownlist", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"dropdownlist", LV_PART_SELECTED, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"dropdownlist", LV_PART_SELECTED, LV_STATE_CHECKED, 0xffffff, 0x1565c0, 255, -1},
    {"dropdownlist", LV_PART_SELECTED, LV_STATE_PRESSED, -1, -1, -1, 35},
    {"roller", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"roller", LV_PART_SELECTED, LV_STATE_DEFAULT, 0xffffff, 0x1565c0, 255, -1},
    {"textarea", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"textarea", LV_PART_TEXTAREA_PLACEHOLDER, LV_STATE_DEFAULT, 0xbdbdbd, -1, -1, -1},
    {"spinbox", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"spinbox", LV_PART_CURSOR, LV_STATE_DEFAULT, 0xffffff, 0x1565c0, 255, -1},
    {"table", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"keyboard", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xf5f5f5, 255, -1},
    {"buttonmatrix", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"calendar", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"chart", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"led", LV_PART_MAIN, LV_STATE_DEFAULT, -1, 0xffffff, 255, -1},
    {"msgbox", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xffffff, 255, -1},
    {"tabview", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xf5f5f5, 255, -1},
    {"tileview", LV_PART_MAIN, LV_STATE_DEFAULT, 0x212121, 0xf5f5f5, 255, -1},
};

// LVGL built without its theme (LV_USE_THEME_DEFAULT 0) gives no widget anything.
template <class D>
concept lvgl_has_a_theme = requires(D* d) { lv_theme_default_init(d, lvgl_primary, lvgl_secondary, false, nullptr); };

// Starts LVGL's own theme, which every new display has, in the colours of the table.
template <class D>
void start_lvgl_theme(D* display) {
  if constexpr (lvgl_has_a_theme<D>) {
    lv_obj_t* screen = lv_display_get_screen_active(display);
    if (!lv_color_eq(lv_theme_get_color_primary(screen), lvgl_primary))
      lv_theme_default_init(display, lvgl_primary, lvgl_secondary, false, LV_FONT_DEFAULT);
  }
}

}  // namespace crui::detail
