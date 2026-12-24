#pragma once

// The Wi-Fi networks around the watch and the ones it knows. The platform tells them, and takes what
// the wearer wants: to look around, to join one and to forget one.

#include <crui/crui.hpp>
#include <crui/list.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace watch {

//! [wifi]
// The platform's number of a network. No network has 0.
struct wifi_id {
  std::uint32_t value;
};

enum class wifi_is {
  joined,
  joining,
  known,       // joined before, and in reach
  open,        // new, with no password
  locked,      // new, with a password
  away,        // joined before, and out of reach
  refused,     // it did not take the password
  not_found,   // it was to be joined, and did not answer
  unsupported  // the platform cannot join its kind
};

// What the platform tells of one network. `bars` is how well it is heard, from 0 to 3, and `known`
// whether the platform keeps its password.
struct wifi_told {
  wifi_id id;
  const char* name;
  wifi_is is;
  int bars;
  bool known;
  bool open;  // it is heard, and asks for no password
};

void set_wifi(std::span<const wifi_told> networks, bool looking);
// Wi-Fi did not start: nothing will be looked for until the next start of the watch.
void set_no_wifi();

// What the wearer wants of the platform since it last took it.
struct wifi_join {
  wifi_id id;
  const char* password;  // "" for one that is open or known; it is wiped at the next call
};
struct wifi_wishes {
  bool look = false;
  std::optional<wifi_join> join{};
  std::optional<wifi_id> forget{};
};
wifi_wishes take_wifi_wishes();
//! [wifi]

// Invented networks, for a host with no Wi-Fi of its own, and one of them that refuses its password.
inline constexpr wifi_id new_sample_network{3};
void set_sample_wifi();
void refuse_the_sample_network();

// What the screens show and do.
inline constexpr std::size_t wifi_name_bytes = 33;
inline constexpr std::size_t most_networks   = 12;

struct wifi_network {
  wifi_id id;  // names the row
  char name[wifi_name_bytes];
  const char* says;
  const char* signal;  // the icon of how well it is heard
  bool joined;
  wifi_is is;
  bool known;
  bool open;
};
inline constinit crui::list<wifi_network, most_networks> networks;

inline constinit crui::state wifi_joined{false};
inline constinit crui::state<const char*> wifi_note{""};
inline constinit crui::state<const char*> wifi_hint{"A 5 GHz network is not heard by this watch."};

// The network the wearer chose, as its page shows it.
inline constinit crui::state<const char*> chosen_name{""};
inline constinit crui::state<const char*> chosen_says{""};
inline constinit crui::state<const char*> chosen_hint{""};
inline constinit crui::state<const char*> chosen_join_text{""};
inline constinit crui::state cannot_join{true};
inline constinit crui::state cannot_forget{true};

void look_for_networks();
// A tap on a network of the list: an open one is joined, a new one with a password asks for it, and
// any other shows its page.
void choose_network(wifi_id id);
// JOIN on the chosen network's page: with the kept password, or by asking for it again.
void join_chosen();
void forget_chosen();
// The password was typed: the platform joins the chosen network with it.
void join_with(const char* password);

}  // namespace watch
