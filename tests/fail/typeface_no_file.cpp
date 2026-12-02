// The token asks for weight 700 and the typeface has only 400.
#include <crui/font.hpp>
#include <crui/crui.hpp>

using namespace crui::units;

constexpr unsigned char barlow_ttf[] = {
#embed "fonts/Barlow-Medium.ttf"
};
constexpr char tokens_json[] = {
#embed "tokens.json"
    , 0};
constexpr auto tok = crui::tokens<tokens_json>;

constexpr auto type = crui::typeface({{"Montserrat", 400, barlow_ttf}});
constexpr auto title = type(tok.text.title);

int main() {}
