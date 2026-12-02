#pragma once

// The header of every page: the title top left, and the step top right as dots and "n / 4". The
// first page ends it in the gear, and the service page has the title alone.

#include "../design/design.hpp"
#include "../design/fonts.hpp"

#include <crui/icons.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/mode_look.hpp>

namespace coffee {

//! [header]
constexpr auto dot(bool on) {
  return crui::group({.look = on ? crui::mode_look<"dot dot-on"> : crui::mode_look<"dot">});
}

constexpr auto header(const char* title, int step, const char* count) {
  return crui::group(
    {.id = "header", .style = crui::look<"header">},
    crui::label({.id = "title", .text = title, .style = crui::look<"title"> | title_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"dots">},
      dot(step >= 1),
      dot(step >= 2),
      dot(step >= 3),
      dot(step >= 4),
      crui::label({.text = count, .look = crui::mode_look<"step">, .style = caption_text})
    )
  );
}

// The header of the drinks: the gear after the step opens the service page.
constexpr auto header(
  const char* title, int step, const char* count, crui::tree_handler auto open
) {
  return crui::group(
    {.id = "header", .style = crui::look<"header">},
    crui::label({.id = "title", .text = title, .style = crui::look<"title"> | title_text}),
    crui::group(
      {.size = {crui::size_content, crui::size_content}, .style = crui::look<"dots">},
      dot(step >= 1),
      dot(step >= 2),
      dot(step >= 3),
      dot(step >= 4),
      crui::label({.text = count, .look = crui::mode_look<"step">, .style = caption_text})
    ),
    crui::button(
      {.id = "gear", .look = crui::mode_look<"gear">, .on_clicked = open},
      crui::icon<"gear">({.style = large_icons})
    )
  );
}

// The header of a page that is no step: the title alone.
constexpr auto header(const char* title) {
  return crui::group(
    {.id = "header", .style = crui::look<"header">},
    crui::label({.id = "title", .text = title, .style = crui::look<"title"> | title_text})
  );
}
//! [header]

}  // namespace coffee
