#pragma once

// LVGL's "get started" examples, rewritten with CppReflectUI.
// Each function builds its example on `screen` and leaves the widgets there,
// as the C original does. tests/examples_get_started.cpp checks that each one
// renders the same pixels as the original.

#include <crui/crui.hpp>

namespace get_started {

constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};

// Every color, radius and opacity of these examples.
inline constexpr auto tok = crui::tokens<tokens_json>;

// One text of LVGL's examples is fainter than crui asks for. It keeps its colors, because the example is
// compared with its original pixel for pixel.
inline constexpr auto original_colors = crui::contrast_unchecked<"the colors are the original's">;

// LVGL's stock widgets are lower than what a finger hits with ease. These keep the original's sizes, for the
// same reason.
inline constexpr auto original_sizes = crui::touch_unchecked<"the sizes are the original's">;

void hello_world(crui::obj screen);  // lv_example_get_started_hello_world
void slider(crui::obj screen);       // lv_example_get_started_slider
void styles(crui::obj screen);       // lv_example_get_started_styles
void button(crui::obj screen);       // lv_example_get_started_button

}  // namespace get_started
