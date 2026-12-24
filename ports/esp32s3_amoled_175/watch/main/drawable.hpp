// Text from outside as the watch's fonts can draw it.

#pragma once

#include <span>
#include <string_view>

// `from` into `to`, with its closing zero: ASCII and the letters of letters.hpp. Typographic quotes, dashes and the
// ellipsis become their ASCII forms, a line break a space, and anything else is left out, as is a character
// that was cut in two. What does not fit is left out whole.
void drawable(std::string_view from, std::span<char> to);
