// `numerals` holds one file, Barlow Condensed Bold, with the characters of a reading.
// `body` is Barlow at weight 500: that font comes from crui::signal::type.
#include <crui/crui.hpp>
#include <crui/signal_type.hpp>

constexpr auto body = crui::signal::numerals(crui::signal::type_tokens.text.body);

int main() {}
