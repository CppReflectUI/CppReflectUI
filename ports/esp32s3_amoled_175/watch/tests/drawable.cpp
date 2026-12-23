// A host check of how text from outside is made drawable.
#include "drawable.hpp"

#include <array>
#include <cstdio>
#include <string_view>

int main() {
  int failures = 0;
  const auto drawn = [&](std::string_view from, std::string_view want, int line) {
    std::array<char, 8> to{};
    drawable(from, to);
    if (std::string_view{to.data()} != want) std::printf("drawable.cpp:%d: %s\n", line, to.data()), ++failures;
  };
  drawn("abc", "abc", __LINE__);
  drawn("\u2018a\u2019\u2026", "'a'...", __LINE__);
  drawn("Zł\u00e9ó", "Złó", __LINE__);     // a letter the fonts lack is left out
  drawn("abcdefghij", "abcdefg", __LINE__);  // as much as fits
  drawn("abcdefł", "abcdef", __LINE__);      // a letter of two bytes does not fit in one
  drawn("ab\xc5", "ab", __LINE__);           // cut in two
  return failures == 0 ? 0 : 1;
}
