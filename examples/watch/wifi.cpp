#include "wifi.hpp"

#include "state.hpp"
#include "typed.hpp"

#include <crui/icons.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace watch {
namespace {

constinit wifi_wishes waiting{};
constinit std::array<char, longest_password + 1> told_word{};  // the platform reads it from here
constinit bool word_taken = false;

constinit wifi_id chosen{};
constinit char chosen_copy[wifi_name_bytes]{};  // the page shows it after the row has gone
constinit wifi_is chosen_state      = wifi_is::away;
constinit bool chosen_needs_no_word = false;  // the platform has it, or there is none
constinit bool chosen_was_open =
  false;  // when it was chosen: one that was locked does not become open

struct words {
  const char* row;
  const char* hint;
  const char* join;  // the word of the button that joins, or none
};

// In the order of wifi_is.
constexpr std::array all_words{
  words{"JOINED", "The watch is online.", ""},
  words{"JOINING...", "It takes a few seconds.", ""},
  words{"KNOWN", "The watch keeps its password.", "JOIN"},
  words{"OPEN", "It has no password.", "JOIN"},
  words{"LOCKED", "It asks for a password.", "JOIN"},
  words{"OUT OF REACH", "The watch keeps its password.", ""},
  words{"WRONG PASSWORD?", "The network refused it.", "AGAIN"},
  words{"NO ANSWER", "The network did not answer.", "AGAIN"},
  words{"NOT SUPPORTED", "The watch cannot join its kind.", ""},
};
static_assert(all_words.size() == std::to_underlying(wifi_is::unsupported) + 1u);

constexpr words words_of(wifi_is is) { return all_words[static_cast<std::size_t>(is)]; }

constexpr std::array signals{
  crui::glyph<"wifi-none">,
  crui::glyph<"wifi-low">,
  crui::glyph<"wifi-medium">,
  crui::glyph<"wifi-high">
};

wifi_network row_of(const wifi_told& told) {
  const std::size_t bars =
    static_cast<std::size_t>(std::clamp<int>(told.bars, 0, signals.size() - 1));
  wifi_network row{
    .id     = told.id,
    .name   = {},
    .says   = words_of(told.is).row,
    .signal = signals[bars],
    .joined = told.is == wifi_is::joined,
    .is     = told.is,
    .known  = told.known,
    .open   = told.open,
  };
  std::strncpy(row.name, told.name, sizeof row.name - 1);
  return row;
}

bool alike(const wifi_network& a, const wifi_network& b) {
  return a.says == b.says && a.signal == b.signal && a.known == b.known && a.open == b.open &&
         std::strcmp(a.name, b.name) == 0;
}

std::optional<std::size_t> place_of(wifi_id id) {
  for (std::size_t at = 0; at < networks.size(); ++at)
    if (networks[at].id.value == id.value) return at;
  return std::nullopt;
}

void show_chosen(wifi_is is, bool known, bool open) {
  const words w        = words_of(is);
  chosen_state         = is;
  chosen_needs_no_word = known || open;
  chosen_says          = w.row;
  chosen_hint          = w.hint;
  chosen_join_text     = w.join;
  cannot_join          = *w.join == 0;
  cannot_forget        = !known;
}

constinit bool wifi_runs = true;

// A row stays where it is while the list is open, so that none moves away under a finger.
void put_in_the_list(const wifi_told& told, std::size_t wanted) {
  const wifi_network row = row_of(told);
  if (const auto at = place_of(told.id)) {
    if (!alike(networks[*at], row)) networks.update(*at, [&](wifi_network& r) { r = row; });
    return;
  }
  // With no memory for its row a network is not shown.
  if (networks.size() < most_networks)
    (void)networks.insert(std::min(wanted, networks.size()), row);
}

void take_out_the_gone(std::span<const wifi_told> told) {
  for (std::size_t at = networks.size(); at-- > 0;) {
    const std::uint32_t id = networks[at].id.value;
    if (std::ranges::none_of(told, [id](const wifi_told& t) { return t.id.value == id; }))
      networks.erase(at);
  }
}

void ask_for_the_password() { nav.replace(screen::wifi_password); }

}  // namespace

void set_wifi(std::span<const wifi_told> told, bool looking) {
  told = told.first(std::min(told.size(), most_networks));
  take_out_the_gone(told);
  for (std::size_t i = 0; i < told.size(); ++i) {
    put_in_the_list(told[i], i);
    if (told[i].id.value == chosen.value)
      show_chosen(told[i].is, told[i].known, told[i].open && chosen_was_open);
  }
  wifi_joined =
    std::ranges::any_of(told, [](const wifi_told& t) { return t.is == wifi_is::joined; });
  wifi_note = looking ? "LOOKING..." : told.empty() ? "NO NETWORK IN REACH" : "WI-FI";
}

void set_no_wifi() {
  wifi_runs = false;
  wifi_note = "NO WI-FI";
  wifi_hint = "Wi-Fi did not start. Restart the watch.";
}

wifi_wishes take_wifi_wishes() {
  if (std::exchange(word_taken, false)) told_word.fill(0);
  word_taken = waiting.join.has_value();
  return std::exchange(waiting, {});
}

namespace {

// sample: begin
void tell_the_samples(wifi_is of_new) {
  const wifi_told samples[] = {
    {{1}, "Home upstairs", wifi_is::joined, 3, true, false},
    {{2}, "Workshop", wifi_is::known, 2, true, false},
    {new_sample_network, "Neighbour 5", of_new, 2, false, false},
    {{4}, "Cafe Corner", wifi_is::open, 1, false, true},
  };
  set_wifi(samples, false);
}
// sample: end

}  // namespace

// sample: begin
void set_sample_wifi() { tell_the_samples(wifi_is::locked); }

void refuse_the_sample_network() { tell_the_samples(wifi_is::refused); }
// sample: end

void look_for_networks() {
  if (!wifi_runs) return;
  waiting.look = true;
  if (networks.empty()) wifi_note = "LOOKING...";
}

void choose_network(wifi_id id) {
  const auto at = place_of(id);
  if (!at) return;
  const wifi_network row = networks[*at];
  chosen                 = id;
  std::memcpy(chosen_copy, row.name, sizeof chosen_copy);
  chosen_name     = chosen_copy;
  chosen_was_open = row.open;
  show_chosen(row.is, row.known, row.open);
  nav.go(row.is == wifi_is::locked ? screen::wifi_password : screen::wifi_network);
  if (row.is == wifi_is::open) join_with("");
}

void join_chosen() {
  if (chosen_state == wifi_is::refused || !chosen_needs_no_word) return ask_for_the_password();
  join_with("");
}

void forget_chosen() {
  waiting.forget = chosen;
  nav.back();
}

void join_with(const char* password) {
  told_word.fill(0);
  std::strncpy(told_word.data(), password, told_word.size() - 1);
  waiting.join     = wifi_join{.id = chosen, .password = told_word.data()};
  word_taken       = false;
  const bool known = !cannot_forget.get();
  show_chosen(wifi_is::joining, known, chosen_needs_no_word && !known);
  if (nav.current() == screen::wifi_password) nav.replace(screen::wifi_network);
}

}  // namespace watch
