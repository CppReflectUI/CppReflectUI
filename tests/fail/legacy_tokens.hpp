#pragma once

// The settings of a compile-fail test that reads a token file in the forms from before the Design Tokens
// Format 2025.10 on purpose: crui::tokens<doc, legacy_tokens>.
#include <crui/crui.hpp>

struct legacy_tokens {};
template <>
inline constexpr crui::config crui::cfg<legacy_tokens>{.rules = {.tokens_legacy_values = true}};
