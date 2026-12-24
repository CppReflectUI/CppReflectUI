// The networks the board knows and the ones it hears: which one to join, which to keep, and what to tell of each.
// The rules alone, with no radio and no flash.

#pragma once

#include "joining.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace board {

// The board keeps the newest five: a sixth pushes the oldest out.
inline constexpr std::size_t most_known = 5;
inline constexpr std::size_t most_heard = 16;

// 802.11 allows a name of 32 bytes, WPA a password of 63; each ends with a zero here.
using net_name = std::array<char, 33>;
using net_word = std::array<char, 65>;

struct known_network {
  net_name name;
  net_word word;
};

enum class net_lock : std::uint8_t { open, word, other };  // other: what the board cannot open

struct heard_network {
  net_name name;
  std::int8_t dbm;
  net_lock lock;
  std::uint8_t channel;
};

enum class net_is : std::uint8_t { joined, joining, known, open, locked, away, refused, not_found, unsupported };

struct told_network {
  std::uint32_t id;
  net_name name;
  net_is is;
  std::uint8_t bars;  // 0 to 3
  bool known;
  bool open;  // it is heard, and asks for no password
};
inline constexpr std::size_t most_told = 12;

struct told_networks {
  std::array<told_network, most_told> all;
  std::size_t count;
  bool looking;
};

constexpr std::string_view text_of(const net_name& name) { return name.data(); }

template <std::size_t N>
constexpr void put(std::string_view from, std::array<char, N>& to) {
  to = {};
  std::ranges::copy(from.substr(0, N - 1), to.begin());
}

constexpr std::uint8_t bars_of(int dbm) {
  constexpr std::array steps{-85, -75, -65};
  return static_cast<std::uint8_t>(std::ranges::count_if(steps, [dbm](int least) { return dbm >= least; }));
}

class networks {
 public:
  constexpr void restore(std::span<const known_network> kept) {
    known_count_ = std::min(kept.size(), most_known);
    std::ranges::copy(kept.first(known_count_), known_.begin());
  }
  constexpr std::span<const known_network> known() const { return {known_.data(), known_count_}; }

  // What a look found. A name heard from several places counts once, as the strongest.
  constexpr void hears(std::span<const heard_network> found) {
    heard_count_ = 0;
    for (const heard_network& one : found)
      if (one.name[0] != 0) hear(one);
    std::ranges::sort(heard(), std::ranges::greater{}, &heard_network::dbm);
  }

  // The strongest network that is known and was not tried since the last one was joined. Without one the next
  // look begins with all of them again.
  constexpr std::optional<known_network> pick() {
    for (const heard_network& one : heard()) {
      const auto at = place_of(one.name);
      if (!at || tried_[*at]) continue;
      tried_[*at] = true;
      target_     = known_[*at];
      given_      = false;
      return target_;
    }
    tried_ = {};
    return std::nullopt;
  }

  // The wearer gives a network, which waits until the radio can take it. With no password a known one is joined
  // with its own; one that is neither known nor heard to be open is refused, so that a password that was expected
  // is never left out in silence.
  constexpr bool give(const net_name& name, const net_word& word) {
    const auto at = place_of(name);
    if (!at && word[0] == 0 && !is_heard_open(name)) return false;
    asked_   = at && word[0] == 0 ? known_[*at] : known_network{name, word};
    trouble_ = net_trouble::none;
    return true;
  }

  // The radio takes the given network now. It is kept once it was joined.
  constexpr std::optional<known_network> take_the_given() {
    if (!asked_) return std::nullopt;
    target_ = *std::exchange(asked_, std::nullopt);
    given_  = true;
    return target_;
  }

  constexpr void failed(net_trouble why) {
    troubled_ = target_.name;
    trouble_  = why;
  }

  // The target was joined. True when what is kept changed.
  constexpr bool joined() {
    tried_ = {};
    if (is_target(troubled_)) trouble_ = net_trouble::none;  // what came of another one is still to be read
    if (!std::exchange(given_, false)) return false;
    keep(target_);
    return true;
  }

  // Puts a network first among the known ones.
  constexpr void keep(const known_network& one) {
    (void)drop(one.name);
    const std::size_t stay = std::min(known_count_, most_known - 1);
    std::shift_right(known_.begin(), known_.begin() + static_cast<std::ptrdiff_t>(stay) + 1, 1);
    known_[0]    = one;
    known_count_ = stay + 1;
    tried_       = {};
  }

  // Forgets a network. True when it was known.
  constexpr bool drop(const net_name& name) {
    const auto at = place_of(name);
    if (!at) return false;
    if (is_asked(name)) asked_ = std::nullopt;
    if (is_target(name)) target_ = {}, given_ = false;
    std::shift_left(known_.begin() + static_cast<std::ptrdiff_t>(*at), known_.end(), 1);
    known_[--known_count_] = {};
    tried_                 = {};
    return true;
  }

  constexpr bool is_target(const net_name& name) const { return text_of(target_.name) == text_of(name); }

  constexpr bool has_given() const { return asked_.has_value(); }
  constexpr bool is_asked(const net_name& name) const { return asked_ && text_of(asked_->name) == text_of(name); }

  // The name behind a number that was told. The numbers are counted, never made from the names: a stranger picks
  // the name of a network, and two of them must not meet in one number. An old number leads nowhere.
  constexpr std::optional<net_name> name_of(std::uint32_t id) const {
    const numbered& one = numbers_[id % numbers_.size()];
    if (id == 0 || one.id != id) return std::nullopt;
    return one.name;
  }

  // The networks for the wearer: the ones heard, the strongest first, then the known ones out of reach. `linked`
  // and `trying` say how it stands with the target.
  constexpr void tell(told_networks& out, bool linked, bool trying) {
    out.count = 0;
    for (const heard_network& one : heard()) add(out, one.name, state_of(one, linked, trying), bars_of(one.dbm));
    for (const known_network& one : known())
      if (!is_heard(one.name)) add(out, one.name, state_of_unheard(one.name, linked, trying), 0);
  }

 private:
  struct numbered {
    std::uint32_t id;
    net_name name;
  };
  // More than are known and heard at once.
  static constexpr std::size_t most_numbered = 2 * (most_known + most_heard);

  constexpr std::uint32_t number_of(const net_name& name) {
    for (const numbered& one : numbers_)
      if (one.id != 0 && text_of(one.name) == text_of(name)) return one.id;
    const std::uint32_t id = ++last_number_;
    numbers_[id % numbers_.size()] = {id, name};
    return id;
  }

  constexpr std::span<heard_network> heard() { return {heard_.data(), heard_count_}; }
  constexpr std::span<const heard_network> heard() const { return {heard_.data(), heard_count_}; }

  // Of two senders of one name, what the board has to expect: a password if any asks for one.
  static constexpr net_lock both(net_lock a, net_lock b) {
    if (a == net_lock::word || b == net_lock::word) return net_lock::word;
    return a == net_lock::open ? b : a;
  }

  constexpr void hear(const heard_network& one) {
    const auto same = std::ranges::find_if(heard(), [&](const heard_network& h) { return text_of(h.name) == text_of(one.name); });
    if (same != heard().end()) {
      same->dbm = std::max(same->dbm, one.dbm);
      // A name is open only where every sender of it is: a stranger can send any name.
      same->lock = both(same->lock, one.lock);
    } else if (heard_count_ < most_heard) {
      heard_[heard_count_++] = one;
    }
  }

  constexpr std::optional<std::size_t> place_of(const net_name& name) const {
    for (std::size_t at = 0; at < known_count_; ++at)
      if (text_of(known_[at].name) == text_of(name)) return at;
    return std::nullopt;
  }
  constexpr bool is_heard(const net_name& name) const {
    return std::ranges::any_of(heard(), [&](const heard_network& h) { return text_of(h.name) == text_of(name); });
  }

  constexpr bool is_heard_open(const net_name& name) const {
    return std::ranges::any_of(heard(), [&](const heard_network& h) {
      return text_of(h.name) == text_of(name) && h.lock == net_lock::open;
    });
  }

  constexpr std::optional<net_is> what_came_of(const net_name& name) const {
    if (trouble_ == net_trouble::none || text_of(troubled_) != text_of(name)) return std::nullopt;
    return trouble_ == net_trouble::refused ? net_is::refused : net_is::not_found;
  }

  // What the board does with a network now, or what came of the last try.
  constexpr std::optional<net_is> now_with(const net_name& name, bool linked, bool trying) const {
    if (is_asked(name)) return net_is::joining;
    if (is_target(name) && (linked || trying)) return linked ? net_is::joined : net_is::joining;
    return what_came_of(name);
  }
  constexpr net_is state_of(const heard_network& one, bool linked, bool trying) const {
    if (const auto now = now_with(one.name, linked, trying)) return *now;
    if (place_of(one.name)) return net_is::known;
    if (one.lock == net_lock::other) return net_is::unsupported;
    return one.lock == net_lock::open ? net_is::open : net_is::locked;
  }
  constexpr net_is state_of_unheard(const net_name& name, bool linked, bool trying) const {
    const auto now = now_with(name, linked, trying);
    return now == net_is::joined || now == net_is::joining ? *now : net_is::away;
  }

  constexpr void add(told_networks& out, const net_name& name, net_is is, std::uint8_t bars) {
    if (out.count == out.all.size()) return;
    out.all[out.count++] = {
      .id    = number_of(name),
      .name  = name,
      .is    = is,
      .bars  = bars,
      .known = place_of(name).has_value(),
      .open  = is_heard_open(name)};
  }

  std::array<known_network, most_known> known_{};
  std::size_t known_count_ = 0;
  std::array<bool, most_known> tried_{};
  std::array<heard_network, most_heard> heard_{};
  std::size_t heard_count_ = 0;
  std::array<numbered, most_numbered> numbers_{};
  std::uint32_t last_number_ = 0;
  std::optional<known_network> asked_;  // given, and not taken by the radio yet
  known_network target_{};              // what the radio joins or has joined
  bool given_ = false;
  net_name troubled_{};
  net_trouble trouble_ = net_trouble::none;
};

}  // namespace board
