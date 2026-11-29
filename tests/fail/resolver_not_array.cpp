#include <lv/lv.hpp>
#include <lv/resolver.hpp>

// A resolver that is one character, not an embedded document.
constexpr char resolver = 'x';
constexpr lv::token_files files{};
constexpr auto tok = lv::resolved_tokens<resolver, files>;
