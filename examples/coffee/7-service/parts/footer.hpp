#pragma once

// The footer of every page: going back bottom left, after a chevron, going on bottom right.

#include "../design/design.hpp"
#include "../design/fonts.hpp"

#include <lv/icons.hpp>
#include <lv/look.hpp>
#include <lv/lv.hpp>
#include <lv/mode_look.hpp>

namespace coffee {

//! [footer]
constexpr auto back(const char* text, lv::tree_handler auto go_to) {
  return lv::button(
    {.look = lv::mode_look<"ghost">, .on_clicked = go_to},
    lv::icon<"caret-left">({.style = small_icons}),
    lv::label({.text = text, .style = label_text})
  );
}

constexpr auto primary(const char* text, lv::tree_handler auto go_to) {
  return lv::button(
    {.look = lv::mode_look<"primary">, .on_clicked = go_to},
    lv::label({.text = text, .style = label_text})
  );
}

// A button with an outline: what stops something, where going back would be.
constexpr auto outline(const char* text, lv::tree_handler auto go_to) {
  return lv::button(
    {.look = lv::mode_look<"outline">, .on_clicked = go_to},
    lv::label({.text = text, .style = label_text})
  );
}

// A place in the footer with nothing in it.
inline constexpr auto nothing = lv::group({.size = {lv::size_content, lv::size_content}});

constexpr auto footer(lv::tree_node auto going_back, lv::tree_node auto going_on) {
  return lv::group({.id = "footer", .style = lv::look<"footer">}, going_back, going_on);
}
//! [footer]

}  // namespace coffee
