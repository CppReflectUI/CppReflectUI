#include <lv/lv.hpp>
#include <lv/resolver.hpp>

// A resolver that is an array of numbers, not of characters.
constexpr int resolver[] = {1};
constexpr lv::token_files files{};
constexpr auto tok = lv::resolved_tokens<resolver, files>;
