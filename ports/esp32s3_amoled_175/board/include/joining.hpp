// When the board joins its network, looks for others and waits: the rules alone, with no radio. The board tells
// them what happened and does what they answer. All of it happens in one task.

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace board {

// What the radio is asked to do next.
enum class net_step {
  nothing,
  join,      // join the best network of the last look; with none of them known, tell ended(not_found)
  set_join,  // set the network the wearer gave, then join it: the radio is idle now, so it takes it
  leave,     // end the link or the try: the end is told with ended()
  look,      // look for networks
  rest       // wait for rest_s() seconds, then tell rested()
};

// Why a network was not joined.
enum class net_trouble { none, not_found, refused, other };

// Why the radio says a try ended: the numbers of ESP-IDF's wifi_err_reason_t, which the board's build compares.
namespace net_reason {
inline constexpr int no_network            = 201;
inline constexpr int no_fitting_security   = 210;
inline constexpr int too_weak_security     = 211;
inline constexpr int too_weak_signal       = 212;
inline constexpr int keys_not_agreed       = 15;  // what a wrong password looks like with WPA2
inline constexpr int not_let_in            = 202;
inline constexpr int no_answer_to_the_keys = 204;
}  // namespace net_reason

constexpr net_trouble trouble_of(int reason) {
  using namespace net_reason;
  constexpr std::array absent{no_network, no_fitting_security, too_weak_security, too_weak_signal};
  constexpr std::array unfit{keys_not_agreed, not_let_in, no_answer_to_the_keys};
  if (std::ranges::contains(absent, reason)) return net_trouble::not_found;
  return std::ranges::contains(unfit, reason) ? net_trouble::refused : net_trouble::other;
}

// The radio takes no new network and looks for none while it tries to join one. So a try ends first, and what the
// wearer asked for begins when the radio has said that it ended. A try that fails is followed by a pause that
// grows, so that the radio is free most of the time when the network is out of reach. Each try begins with a look,
// which tells the best of the known networks.
class joining {
 public:
  // The radio runs; `known` says whether a network is set.
  constexpr net_step started(bool known) {
    known_ = known;
    return next();
  }

  // The wearer gave a network.
  constexpr net_step given() {
    given_ = known_ = true;
    try_afresh();
    return next();
  }

  // Whether a network is known, from now on.
  constexpr void knows(bool any) { known_ = any; }

  // The wearer took back a network that was given and is not tried yet.
  constexpr void took_back() { given_ = false; }

  // The wearer gave up the network that is joined or tried.
  constexpr net_step gave_up() {
    drop_ = link_ != link::off;
    return next();
  }

  // The wearer wants to see the networks around.
  constexpr net_step asked_to_look() {
    look_ = true;
    try_afresh();
    return next();
  }

  // The board has an address. One that comes while the link is being left is of no use.
  constexpr net_step joined() {
    if (link_ != link::joining) return net_step::nothing;
    link_    = link::joined;
    failed_  = 0;
    trouble_ = net_trouble::none;
    return next();
  }

  // The link, or the try to make one, ended.
  constexpr net_step ended(net_trouble why) {
    const bool wanted = std::exchange(link_, link::off) == link::leaving;
    seen_ = false;
    drop_ = false;
    if (wanted || !known_ || given_) return next();
    trouble_ = why;
    if (look_) return next();
    resting_ = true;
    rest_s_  = rests[failed_];
    if (failed_ + 1 < rests.size()) ++failed_;
    return net_step::rest;
  }

  constexpr net_step rested() {
    resting_ = false;
    return next();
  }

  // The radio has looked, or could not.
  constexpr net_step looked() {
    looking_ = false;
    seen_    = true;
    return next();
  }

  constexpr int rest_s() const { return rest_s_; }
  constexpr bool is_joined() const { return link_ == link::joined; }
  constexpr bool is_joining() const { return link_ == link::joining; }
  constexpr bool is_looking() const { return looking_ || look_; }
  constexpr net_trouble trouble() const { return trouble_; }

 private:
  enum class link { off, joining, joined, leaving };

  // Seconds. The last one is how long the watch may take to notice a network that is back.
  static constexpr std::array rests{1, 2, 5, 15, 30, 60};

  constexpr void try_afresh() {
    failed_  = 0;
    resting_ = false;
    trouble_ = net_trouble::none;
  }

  constexpr net_step next() {
    if (looking_ || link_ == link::leaving) return net_step::nothing;
    if (drop_) return leave();
    if (given_) return take_the_given();
    if (look_) return begin_to_look();
    if (!wants_a_link()) return net_step::nothing;
    if (!seen_) return begin_to_look();
    seen_      = false;
    asked_for_ = false;
    link_      = link::joining;
    return net_step::join;
  }

  constexpr bool wants_a_link() const { return known_ && !resting_ && link_ == link::off; }

  constexpr net_step leave() {
    link_ = link::leaving;
    return net_step::leave;
  }

  constexpr net_step take_the_given() {
    if (link_ != link::off) return leave();
    given_     = false;
    asked_for_ = true;
    link_      = link::joining;
    return net_step::set_join;
  }

  constexpr net_step begin_to_look() {
    if (link_ == link::joining) return asked_for_ ? net_step::nothing : leave();
    look_    = false;
    looking_ = true;
    return net_step::look;
  }

  link link_           = link::off;
  bool known_          = false;
  bool given_          = false;
  bool asked_for_      = false;  // the try is of the network the wearer gave: a look waits for its end
  bool look_           = false;
  bool looking_        = false;
  bool seen_           = false;  // the last look is fresh
  bool drop_           = false;
  bool resting_        = false;
  std::size_t failed_  = 0;
  int rest_s_          = 0;
  net_trouble trouble_ = net_trouble::none;
};

}  // namespace board
