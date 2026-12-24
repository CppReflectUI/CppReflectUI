// The password of a network, typed with groups of letters: a tap opens a group, the next one takes a
// letter. Every target is large, at the price of two taps for a letter.

#include "../typed.hpp"

#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"
#include "../wifi.hpp"

#include <crui/computed.hpp>
#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

#include <array>
#include <cstring>

namespace watch {
namespace {

using namespace crui::units;

//! [typing]
constinit typed_password word;
constinit crui::state on_page{key_page::small};
constinit crui::state opened{crui::counter{0}};  // the open group, counted from 1, or 0 for none
constinit crui::state in_clear{false};
constinit crui::state long_enough{false};

// As much of the end of the password as fits the width of the face there.
char reading[15];
constinit crui::state<const char*> shown{""};

void show_the_word() {
  word.show(reading, in_clear.get());
  shown       = reading;
  long_enough = word.may_join();
}

// Each character as a text of its own.
constexpr auto texts = [] {
  std::array<std::array<char, 2>, 128> all{};
  for (std::size_t c = 0; c < all.size(); ++c) all[c][0] = static_cast<char>(c);
  return all;
}();

char letter_at(key_page page, crui::counter group, std::size_t at) {
  if (group.value == 0) return 0;
  const std::string_view letters = group_of(page, static_cast<std::size_t>(group.value - 1));
  return at < letters.size() ? letters[at] : char{0};
}

const char* text_of(char c) {
  return c == ' ' ? "SPACE" : texts[static_cast<std::size_t>(c)].data();
}

template <std::size_t Key>
constinit crui::computed group_text{[](key_page page) { return group_of(page, Key); }, on_page};

template <std::size_t At>
constinit crui::computed letter_text{
  [](key_page page, crui::counter group) { return text_of(letter_at(page, group, At)); },
  on_page,
  opened
};

template <std::size_t At>
constinit crui::computed no_letter{
  [](key_page page, crui::counter group) { return letter_at(page, group, At) == 0; },
  on_page,
  opened
};

template <std::size_t At>
void take_letter() {
  const char c = letter_at(on_page.get(), opened.get(), At);
  opened       = crui::counter{0};
  if (c != 0) word.add(c);
  show_the_word();
}
//! [typing]

void take_back() {
  word.take_back();
  show_the_word();
}

void other_case() {
  on_page = on_page.get() == key_page::small ? key_page::capital : key_page::small;
}

void show_or_hide() {
  in_clear = !in_clear.get();
  show_the_word();
}

void join() {
  if (!word.may_join()) return;
  join_with(word.text());
  word.wipe();
}

constinit crui::computed case_text{
  [](key_page page) { return page == key_page::small ? "ABC" : "abc"; }, on_page
};
constinit crui::computed show_text{[](bool open) { return open ? "HIDE" : "SHOW"; }, in_clear};
constinit crui::computed join_text{
  [](bool enough) { return enough ? "JOIN" : "8 OR MORE"; }, long_enough
};
constinit crui::computed no_group{[](crui::counter group) { return group.value == 0; }, opened};

constexpr auto key(auto text, crui::tree_handler auto pressed) {
  return crui::button(
    {.style = crui::look<"key"> | small_key, .on_clicked = pressed},
    crui::label({.align = "center", .text = text, .style = label_text})
  );
}

template <std::size_t Key>
constexpr auto group_key() {
  return key(crui::bind(group_text<Key>), [] {
    opened = crui::counter{static_cast<int>(Key) + 1};
  });
}

constexpr auto row(crui::tree_node auto... keys) {
  return crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"key-row">}, keys...
  );
}

template <std::size_t At>
constexpr auto letter_tile() {
  return crui::button(
    {
      .hidden     = crui::bind(no_letter<At>),
      .style      = crui::look<"tile">,
      .on_clicked = &take_letter<At>,
    },
    crui::label({.text = crui::bind(letter_text<At>), .style = message_body})
  );
}

constexpr auto letter_row(crui::tree_node auto... tiles) {
  return crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"tile-row">}, tiles...
  );
}

// The letters of the open group cover the keys.
constexpr auto letters = crui::group(
  {.hidden = crui::bind(no_group), .scroll_dir = "none", .style = crui::look<"letters">},
  letter_row(letter_tile<0>(), letter_tile<1>()), letter_row(letter_tile<2>(), letter_tile<3>()),
  key("BACK", [] { opened = crui::counter{0}; })
);

constexpr auto keys = crui::group(
  {.size = {crui::size_content, crui::size_content}, .style = crui::look<"keys">},
  row(group_key<0>(), group_key<1>(), group_key<2>(), key("DEL", &take_back)),
  row(group_key<3>(), group_key<4>(), group_key<5>(), key(crui::bind(case_text), &other_case)),
  row(
    group_key<6>(), group_key<7>(), key("123", [] { on_page = key_page::digits; }),
    key("#+=", [] { on_page = key_page::signs; })
  ),
  row(
    crui::button(
      {.style = crui::look<"key-wide"> | small_key, .on_clicked = &show_or_hide},
      crui::label({.align = "center", .text = crui::bind(show_text), .style = label_text})
    ),
    crui::button(
      {
        .checked    = crui::bind(long_enough),
        .style      = crui::look<"key-wide"> | small_key,
        .on_clicked = &join,
      },
      crui::label({.align = "center", .text = crui::bind(join_text), .style = label_text})
    )
  )
);

// Both texts stand over the letters, which cover the keys with the ground of the page.
constexpr auto over_the_keys = crui::text_ground(sig.color.ground);

constexpr auto password = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &not_a_tap}, keys, letters,
  crui::label({
    .long_mode = "dots",
    .text      = crui::bind(chosen_name),
    .style     = crui::look<"typed-name"> | caption_text | over_the_keys,
  }),
  crui::label(
    {.text = crui::bind(shown), .style = crui::look<"typed"> | message_body | over_the_keys}
  )
);

// Each password is typed from its first letter.
void begin(crui::held<password>) {
  word.wipe();
  opened   = crui::counter{0};
  on_page  = key_page::small;
  in_clear = false;
  std::memset(reading, 0, sizeof reading);
  show_the_word();
}

}  // namespace

constinit const crui::page wifi_password_page = crui::page_of<password, {.on_front = &begin}>;

}  // namespace watch
