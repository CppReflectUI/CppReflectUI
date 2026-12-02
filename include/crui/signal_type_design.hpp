#pragma once

// The design of Signal's fonts, for crui/signal_fonts.hpp and for the files of the library
// cppreflectui::signal_type that draw them. A file that defines a font must do so before any file-level
// constant names it, and crui/signal_fonts.hpp names two (`body_font`, `label_font`): so the design
// is here, and the themes are there.

#include <crui/look.hpp>
#include <crui/signal.hpp>

namespace crui::signal {

namespace detail {

constexpr char type_json[] = {
#embed "signal/type.json"
    , 0};

}  // namespace detail

// Signal's typography: `type_tokens.font.display`, `type_tokens.text.title` and so on.
inline constexpr auto type_tokens = crui::tokens<detail::type_json, detail::signal_settings>;

// The design of Signal's fonts: the second argument of crui::font_of for a font of the library.
struct type_design {};

}  // namespace crui::signal

template <>
inline constexpr crui::design_of<decltype(crui::signal::type_tokens)> crui::design<crui::signal::type_design>{
    .tokens = crui::signal::type_tokens};
