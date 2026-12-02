#pragma once

// The footer of every page: going back bottom left, after a chevron, going on bottom right.

#include "../design/design.hpp"
#include "../design/fonts.hpp"

#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>

namespace coffee {

//! [footer]
constexpr auto back(const char* text, crui::tree_handler auto go_to) {
  return crui::button(
    {.look = crui::mode_look<"ghost">, .on_clicked = go_to},
    crui::icon<"caret-left">({.style = small_icons}),
    crui::label({.text = text, .style = label_text})
  );
}

constexpr auto primary(const char* text, crui::tree_handler auto go_to) {
  return crui::button(
    {.look = crui::mode_look<"primary">, .on_clicked = go_to},
    crui::label({.text = text, .style = label_text})
  );
}

// A button with an outline: what stops something, where going back would be.
constexpr auto outline(const char* text, crui::tree_handler auto go_to) {
  return crui::button(
    {.look = crui::mode_look<"outline">, .on_clicked = go_to},
    crui::label({.text = text, .style = label_text})
  );
}

// A place in the footer with nothing in it.
inline constexpr auto nothing = crui::group({.size = {crui::size_content, crui::size_content}});

constexpr auto footer(crui::tree_node auto going_back, crui::tree_node auto going_on) {
  return crui::group({.id = "footer", .style = crui::look<"footer">}, going_back, going_on);
}
//! [footer]

}  // namespace coffee
