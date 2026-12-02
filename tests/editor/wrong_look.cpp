// A look that names no group of the token file is marked where it is written. Read by Clang
// with the editor stubs only (the test editor_wrong_look); GCC reports it with CppReflectUI's own text
// and lists the groups it could have meant.
#include <crui/look.hpp>
#include <crui/crui.hpp>

constexpr char tokens_json[] = {
#embed "tokens.json"
    , 0};
constexpr auto tok = crui::tokens<tokens_json>;

template <>
inline constexpr crui::design_of<decltype(tok)> crui::design<crui::override>{.tokens = tok};

constexpr auto right = crui::box({.style = crui::look<"tile-print">});
constexpr auto several = crui::box({.style = crui::look<"tile tile-print">});
constexpr auto spelled_either_way = crui::box({.style = crui::look<"tile-ink-level"> | crui::look<"tile_ink_level">});

// expected-error@*:* {{this look names no group of the token file}}
constexpr auto typo = crui::box({.style = crui::look<"tile.pritn">});

// expected-error@*:* {{this look names no group of the token file}}
constexpr auto in_a_list = crui::box({.style = crui::look<"tile tile-scann">});
