// Every font that draws text from outside the watch, such as the title of a calendar's entry, has every
// letter that such text may hold. A letter that a font lacks shows as an empty box.

#include "../design/fonts.hpp"
#include "../letters.hpp"

#include <crui/crui.hpp>
#include <crui/look.hpp>

#include <cstdio>
#include <string_view>

namespace {

// The letters are all of two bytes in UTF-8.
constexpr int in_a_byte = 6;  // bits of the letter in its second byte
constexpr int low_bits  = 0x3f;
constexpr int lead_bits = 0x1f;

int missing_in(const char* name, const crui::drawn_font* font) {
  constexpr std::string_view letters = watch::letters_beyond_ascii;
  int missing                        = 0;
  for (std::size_t at = 0; at < letters.size(); at += 2) {
    const auto lead   = static_cast<unsigned char>(letters[at]);
    const auto second = static_cast<unsigned char>(letters[at + 1]);
    const auto letter =
      static_cast<unsigned>((lead & lead_bits) << in_a_byte | (second & low_bits));
    lv_font_glyph_dsc_t glyph{};                                        // C API
    const bool found = lv_font_get_glyph_dsc(font, &glyph, letter, 0);  // C API
    if (found && glyph.box_w > 0) continue;
    std::printf("%s has no U+%04X\n", name, letter);
    ++missing;
  }
  return missing;
}

}  // namespace

int main() {
  crui::application app;
  const int missing = missing_in("text.title", *crui::font_of<"text.title">) +
                      missing_in("text.label", *crui::font_of<"text.label">) +
                      missing_in("text.caption", *crui::font_of<"text.caption">) +
                      missing_in("text.message", *crui::font_of<"text.message">);
  if (missing == 0) std::puts("ok");
  return missing == 0 ? 0 : 1;
}
