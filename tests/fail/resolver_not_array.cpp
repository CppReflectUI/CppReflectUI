#include <crui/crui.hpp>
#include <crui/resolver.hpp>

// A resolver that is one character, not an embedded document.
constexpr char resolver = 'x';
constexpr crui::token_files files{};
constexpr auto tok = crui::resolved_tokens<resolver, files>;
