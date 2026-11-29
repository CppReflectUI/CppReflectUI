#include <lv/lv.hpp>

// lv::resolved_tokens without its header.
constexpr char resolver[] = R"({"version": "2025.10", "resolutionOrder": []})";
constexpr lv::token_files files{};
constexpr auto tok = lv::resolved_tokens<resolver, files>;
