#include <crui/crui.hpp>

// A token file that refers to more files than the reader takes.
constexpr char a[] = R"({"a": {"$type": "number", "x": {"$value": 1}}})";
constexpr char project[] = R"({"p": {"y": {"$value": "{a.x}"}}})";
constexpr auto tok = crui::tokens_over<project, a, a, a, a, a>;
