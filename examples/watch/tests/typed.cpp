// Every character a Wi-Fi password may have can be typed, once each, and what is typed is what joins.
#include "../typed.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

void check(bool holds, const char* what) {
  if (holds) return;
  std::printf("FAIL: %s\n", what);
  std::exit(1);
}

void every_character_has_one_key() {
  std::string all;
  for (const auto& page : watch::key_groups)
    for (const std::string_view group : page) {
      check(!group.empty() && group.size() <= watch::letters_a_group, "a key holds one to four");
      all += group;
    }
  std::ranges::sort(all);
  std::string wanted;
  for (char c = ' '; c <= '~'; ++c) wanted += c;  // WPA: ASCII from 32 to 126
  check(all == wanted, "the four pages hold every character once");
}

void what_is_typed_is_kept_and_hidden() {
  watch::typed_password word;
  char shown[6];
  for (const char c : std::string_view{"abcdefg"}) word.add(c);
  check(!word.may_join(), "seven characters are too few");
  word.add('H');
  check(word.may_join() && std::string_view{word.text()} == "abcdefgH", "eight are enough");
  word.show(shown, false);
  check(std::string_view{shown} == "****H", "only the newest can be read");
  word.show(shown, true);
  check(std::string_view{shown} == "defgH", "SHOW opens the end of it");
  word.take_back();
  word.show(shown, false);
  check(word.size() == 7 && std::string_view{shown} == "****g", "DEL takes the newest");
  for (int i = 0; i < 100; ++i) word.add('x');
  check(word.size() == watch::longest_password, "a password ends at 63 characters");
  word.wipe();
  word.take_back();
  word.show(shown, true);
  check(word.size() == 0 && shown[0] == 0, "nothing is left of it");
  check(
    std::ranges::count(word.text(), word.text() + watch::longest_password + 1, 0) == 64,
    "not in memory either"
  );
}

}  // namespace

int main() {
  every_character_has_one_key();
  what_is_typed_is_kept_and_hidden();
  std::puts("ok");
  return 0;
}
