#pragma once

// A password typed with groups of letters: eight keys of up to four characters each, on four pages
// that hold every character a Wi-Fi password may have. A key opens its group, and the next tap takes
// one character of it. The rules alone, with no screen.

#include <array>
#include <cstddef>
#include <string_view>

namespace watch {

//! [groups]
enum class key_page { small, capital, digits, signs };

inline constexpr std::size_t groups_a_page   = 8;
inline constexpr std::size_t letters_a_group = 4;

inline constexpr std::array<std::array<const char*, groups_a_page>, 4> key_groups{{
  {"abc", "def", "ghi", "jkl", "mno", "pqrs", "tuv", "wxyz"},
  {"ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV", "WXYZ"},
  {"123", "456", "789", "0 ", ".-_@", "!?#$", "%&*+", "=/:;"},
  {"()", "<>", "[]", "{}", ",'", "\"`", "\\|", "^~"},
}};
//! [groups]

constexpr const char* group_of(key_page page, std::size_t key) {
  return key_groups[static_cast<std::size_t>(page)][key];
}

// WPA's limits for a password.
inline constexpr std::size_t shortest_password = 8;
inline constexpr std::size_t longest_password  = 63;

class typed_password {
 public:
  // A character past the longest password is not taken.
  constexpr void add(char c) {
    if (size_ < longest_password) text_[size_++] = c;
    text_[size_] = 0;
  }
  constexpr void take_back() {
    if (size_ > 0) text_[--size_] = 0;
  }
  // No character stays in memory.
  constexpr void wipe() {
    text_ = {};
    size_ = 0;
  }
  constexpr bool may_join() const { return size_ >= shortest_password; }
  constexpr std::size_t size() const { return size_; }
  constexpr const char* text() const { return text_.data(); }

  // What the screen shows: the last `N - 1` characters, all but the newest as stars unless `open`.
  template <std::size_t N>
  constexpr void show(char (&into)[N], bool open) const {
    const std::size_t shown = size_ < N - 1 ? size_ : N - 1;
    for (std::size_t i = 0; i < shown; ++i) {
      const std::size_t at = size_ - shown + i;
      into[i]              = open || at + 1 == size_ ? text_[at] : '*';
    }
    into[shown] = 0;
  }

 private:
  std::array<char, longest_password + 1> text_{};
  std::size_t size_ = 0;
};

}  // namespace watch
