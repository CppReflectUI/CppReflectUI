#pragma once

// The header of every page: the title top left, and the step top right as dots and "n / 4".

#include "../design/design.hpp"
#include "../design/fonts.hpp"

#include <lv/look.hpp>
#include <lv/lv.hpp>

namespace coffee {

//! [header]
constexpr auto dot(bool on) {
  return lv::group({.style = on ? lv::look<"dot dot-on"> : lv::look<"dot">});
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
      lv::label({.text = count, .style = lv::look<"step"> | caption_text})
    )
  );
}
//! [header]

}  // namespace coffee
