#pragma once

// The registration of a project, in a header that every file includes: the way crui::look is meant
// to be used. tests/look_link_main.cpp and tests/look_link_cards.cpp include it and link together.

#include <crui/font.hpp>
#include <crui/look.hpp>
#include <crui/crui.hpp>

namespace link_project {

constexpr char tokens_json[] = {
#embed "look_tokens.json"
    , 0};
constexpr unsigned char barlow[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr auto tok = crui::tokens<tokens_json>;

}  // namespace link_project

template <>
inline constexpr crui::design_of<decltype(link_project::tok)> crui::design<crui::override>{
    .tokens = link_project::tok, .type = crui::typeface({{"Barlow", 500, link_project::barlow}})};

// Defined in look_link_cards.cpp.
crui::obj mount_card(crui::obj parent);
