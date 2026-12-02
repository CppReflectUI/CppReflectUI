#include <crui/crui.hpp>
#include <crui/resolver.hpp>

// A resolver that is an array of numbers, not of characters.
constexpr int resolver[] = {1};
constexpr crui::token_files files{};
constexpr auto tok = crui::resolved_tokens<resolver, files>;
