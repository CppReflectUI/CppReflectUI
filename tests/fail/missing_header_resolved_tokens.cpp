#include <crui/crui.hpp>

// crui::resolved_tokens without its header.
constexpr char resolver[] = R"({"version": "2025.10", "resolutionOrder": []})";
constexpr crui::token_files files{};
constexpr auto tok = crui::resolved_tokens<resolver, files>;
