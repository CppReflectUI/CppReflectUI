#pragma once

// The header of every page: the title top left, and the step top right as dots and "n / 4". The
// first page ends it in the gear, and the service page has the title alone.

#include "../design/design.hpp"
#include "../design/fonts.hpp"

#include <lv/icons.hpp>
#include <lv/look.hpp>
#include <lv/lv.hpp>
#include <lv/mode_look.hpp>

namespace coffee {

//! [header]
constexpr auto dot(bool on) {
  return lv::group({.look = on ? lv::mode_look<"dot dot-on"> : lv::mode_look<"dot">});
}

constexpr auto header(const char* title, int step, const char* count) {
  return lv::group(
    {.id = "header", .style = lv::look<"header">},
    lv::label({.id = "title", .text = title, .style = lv::look<"title"> | title_text}),
    lv::group(
      {.size = {lv::size_content, lv::size_content}, .style = lv::look<"dots">},
      dot(step >= 1),
      dot(step >= 2),
      dot(step >= 3),
      dot(step >= 4),
      lv::label({.text = count, .look = lv::mode_look<"step">, .style = caption_text})
    )
  );
}

// The header of the drinks: the gear after the step opens the service page.
constexpr auto header(const char* title, int step, const char* count, lv::tree_handler auto open) {
  return lv::group(
    {.id = "header", .style = lv::look<"header">},
    lv::label({.id = "title", .text = title, .style = lv::look<"title"> | title_text}),
    lv::group(
      {.size = {lv::size_content, lv::size_content}, .style = lv::look<"dots">},
      dot(step >= 1),
      dot(step >= 2),
      dot(step >= 3),
      dot(step >= 4),
      lv::label({.text = count, .look = lv::mode_look<"step">, .style = caption_text})
    ),
    lv::button(
      {.id = "gear", .look = lv::mode_look<"gear">, .on_clicked = open},
      lv::icon<"gear">({.style = large_icons})
    )
  );
}

// The header of a page that is no step: the title alone.
constexpr auto header(const char* title) {
  return lv::group(
    {.id = "header", .style = lv::look<"header">},
    lv::label({.id = "title", .text = title, .style = lv::look<"title"> | title_text})
  );
}
//! [header]

}  // namespace coffee
