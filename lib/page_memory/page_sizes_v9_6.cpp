// The widgets of LVGL v9.6.1 and the struct of each. A list kept by hand: when this version of LVGL changes,
// compare it with the new version's widgets and their structs. tools/check_page_sizes.py compares the names.

#include "page_sizes_probe.hpp"

namespace {

constexpr widget widgets[] = {
    {"obj", size_of_complete<lv_obj_t>()},
    {"image", size_of_complete<lv_image_t>()},
    {"animimg", size_of_complete<lv_animimg_t>()},
    {"arc", size_of_complete<lv_arc_t>()},
    {"arclabel", size_of_complete<lv_arclabel_t>()},
    {"label", size_of_complete<lv_label_t>()},
    {"bar", size_of_complete<lv_bar_t>()},
    {"canvas", size_of_complete<lv_canvas_t>()},
    {"button", size_of_complete<lv_button_t>()},
    {"buttonmatrix", size_of_complete<lv_buttonmatrix_t>()},
    {"calendar", size_of_complete<lv_calendar_t>()},
    {"chart", size_of_complete<lv_chart_t>()},
    {"checkbox", size_of_complete<lv_checkbox_t>()},
    {"dropdown", size_of_complete<lv_dropdown_t>()},
    {"imagebutton", size_of_complete<lv_imagebutton_t>()},
    {"keyboard", size_of_complete<lv_keyboard_t>()},
    {"led", size_of_complete<lv_led_t>()},
    {"line", size_of_complete<lv_line_t>()},
    {"list", size_of_complete<lv_obj_t>()},
    {"menu", size_of_complete<lv_menu_t>()},
    {"menu_cont", size_of_complete<lv_obj_t>()},
    {"menu_section", size_of_complete<lv_obj_t>()},
    {"menu_separator", size_of_complete<lv_obj_t>()},
    {"msgbox", size_of_complete<lv_msgbox_t>()},
    {"roller", size_of_complete<lv_roller_t>()},
    {"scale", size_of_complete<lv_scale_t>()},
    {"slider", size_of_complete<lv_slider_t>()},
    {"spangroup", size_of_complete<lv_spangroup_t>()},
    {"textarea", size_of_complete<lv_textarea_t>()},
    {"spinbox", size_of_complete<lv_spinbox_t>()},
    {"spinner", size_of_complete<lv_obj_t>()},
    {"switch", size_of_complete<lv_switch_t>()},
    {"table", size_of_complete<lv_table_t>()},
    {"tabview", size_of_complete<lv_tabview_t>()},
    {"tileview", size_of_complete<lv_tileview_t>()},
    {"win", size_of_complete<lv_win_t>()},
};

}  // namespace

extern const sizes_text crui_page_sizes;
const sizes_text crui_page_sizes = text_of(widgets);
