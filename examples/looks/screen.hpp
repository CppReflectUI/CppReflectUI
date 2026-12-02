#pragma once

// A small screen written with looks: the code says what each element is, tokens.json says how
// it looks. docs/looks.md walks through this file.

#include <crui/font.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>
#include <crui/repeat.hpp>

namespace looks {

//! [registration]
constexpr char tokens_json[] = {
#embed "tokens.json"
  , 0
};
constexpr unsigned char barlow[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto tok = crui::tokens<tokens_json>;
//! [registration]

}  // namespace looks

//! [design]
template <>
inline constexpr crui::design_of<decltype(looks::tok)> crui::design<crui::override>{
  .tokens = looks::tok, .type = crui::typeface({{"Barlow", 500, looks::barlow}})
};
//! [design]

namespace looks {

enum class action { none, print, scan, copy };

struct names {
  static constexpr char print[] = "Print";
  static constexpr char scan[]  = "Scan";
  static constexpr char copy[]  = "Copy";
};

//! [tree]
constexpr auto tile = []<action Action> {
  return crui::button(
    {.style = crui::look<"tile"> | crui::look_of<"tile", Action>},
    crui::label({.text = crui::like<Action, names>})
  );
};

constexpr auto ui = crui::group(
  {.style = crui::look<"page">}, crui::label({.text = "Printer", .style = crui::look<"title">}),
  crui::group(
    {.style = crui::look<"tiles">}, crui::for_each<action, crui::but<action::none>>(tile)
  ),
  crui::label({
    .checked = true,
    .text    = "Ready to print",
    .style   = crui::look<"status">,
  })
);
//! [tree]

}  // namespace looks
