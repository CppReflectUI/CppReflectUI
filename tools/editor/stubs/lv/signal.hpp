#pragma once

// Editor stub of lv/signal.hpp: Signal, the design system of CppReflectUI, as a ready theme.

#include <lv/signal_tokens.hpp>
#include <lv/theme.hpp>
#include <lv/tokens.hpp>

namespace lv::signal {

/// Signal's token files, for a project file whose aliases name Signal's tokens:
/// lv::tokens_over<tokens_json, lv::signal::day_document>.
constexpr char dark_document[] = {0};
/// Signal's token file of the day theme.
constexpr char day_document[] = {0};
/// Signal's files for a resolver document (lv::resolved_tokens), by the path CppReflectUI's CMake copies them to in
/// the project's build tree: "cppreflectui/signal/day.json".
inline constexpr token_file_entry day_file = token_file<"cppreflectui/signal/day.json", day_document>;
/// Signal's dark file for a resolver document: "cppreflectui/signal/dark.json".
inline constexpr token_file_entry dark_file = token_file<"cppreflectui/signal/dark.json", dark_document>;

/// The two looks of Signal as a state a display can follow: display.follow(mode, {day, dark}).
enum class mode { day, dark };

/// The design tokens of Signal's dark theme, for your own styles:
/// lv::signal::dark_tokens.color.muted.
inline constexpr lv::stub::signal_dark_tokens dark_tokens{};
/// The design tokens of Signal's day theme.
inline constexpr lv::stub::signal_day_tokens day_tokens{};

/// Signal for indoor devices and OLED screens: lv::display display{app, frame, lv::signal::dark}.
inline constexpr lv::theme_styles dark = lv::stub::theme_access::some();
/// Signal for screens read in sunlight.
inline constexpr lv::theme_styles day = lv::stub::theme_access::some();

}  // namespace lv::signal
