#include <crui/crui.hpp>
constexpr auto root = *crui::json::value::parse(
    R"({"g": {"a": {"$value": "{g.b}"}, "b": {"$value": "{g.a}"}}})");
constexpr auto d = crui::detail::follow_alias(root, "{g.a}", 0);
