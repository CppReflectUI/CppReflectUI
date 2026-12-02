// A unit that is none of the limit's is a compile error that says what is valid.
#include <crui/detail/json_fault.hpp>  // as the header that cppreflectui_settings() writes does
#include <crui/detail/settings.hpp>

constexpr char doc[] = R"({"limits": {"compile_time_image": {"value": 4096, "unit": "pix"}}})";
constexpr crui::settings_text text{doc, sizeof doc - 1, "test.json"};
constexpr crui::config read = crui::detail::settings_from<crui::config, text>();
