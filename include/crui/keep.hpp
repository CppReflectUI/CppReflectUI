#pragma once

// Settings that outlive the program: a struct of states, and a crui::keeper that reads them from a store
// when the program starts and writes each one a while after it changed.
//
//   struct settings {
//     crui::state_between<crui::counter, 0, 100> volume{crui::counter{40}};
//     crui::state<bool> muted{false};
//     crui::state<theme_mode> mode{theme_mode::day};
//   };
//   constinit settings set;
//
//   flash store;                      // the platform's: see crui::kept_store
//   crui::keeper keeps{store, set};   // after the application, before the tree is mounted
//
// Every member is kept, so there is no list beside the struct to forget one in. The member's name is the key it
// is kept under: a member with a new name starts from its default again.
//
// What is read is checked before it becomes a value, as anything from outside the program is. A number outside
// its range, or a number that no enumerator has, is not taken: the state keeps its default. So a number is a
// crui::state_between, and a bool and an enum are a crui::state. An enum is kept by the numbers of its enumerators:
// give them numbers of their own if their order may change.
//
// A change is written once no kept state has changed for `rest` (2 s if it is left out), and only what differs
// from what the store has: a value that is dragged is written once. What changes within that time before the
// power goes is lost, and a value that never rests is never written, so keep no clock and no animation here.
// save() writes at once, for a program that knows that it ends; the destructor calls it.
//
// The keeper allocates one timer of LVGL. Like all of LVGL, use it from the UI thread only.

#include <crui/computed.hpp>
#include <crui/detail/missing.hpp>
#include <crui/state.hpp>
#include <crui/units.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/keep.hpp"> = true;
}  // namespace crui::detail

namespace crui {

namespace detail {
// What a range is for: a number. A bool and an enum say themselves what they may be.
template <class T>
concept kept_number = state_value<T> && !std::same_as<T, bool> && !std::is_enum_v<T> && !std::same_as<T, length> &&
                      !std::same_as<T, lv_color_t> && !std::is_pointer_v<T>;
}  // namespace detail

// A state of a number that says what the number may be, from Least to Most, both included:
//   crui::state_between<crui::counter, 0, 100> volume{crui::counter{40}};
// It is a crui::state in all else, and the range is checked where the value starts, and where it is read and
// written by a keeper: what a program sets in between is its own to keep in range.
template <class T, std::int32_t Least, std::int32_t Most>
class state_between : public state<T> {
  static_assert(detail::kept_number<T>,
                "crui::state_between says what a number may be. A bool and an enum know their values: leave the range "
                "out, crui::state<bool> muted{false};");
  static_assert(Least <= Most, "crui::state_between<T, Least, Most>: Least is more than Most, so no number is in between.");

 public:
  static constexpr bool may_be(std::int32_t number) { return number >= Least && number <= Most; }

  constexpr explicit state_between(T start)
    pre(may_be(detail::number_of(start)))
      : state<T>{start} {}
  using state<T>::operator=;
};

// A crui::computed, an effect and a wait follow it as they follow the state it is.
template <class T, std::int32_t Least, std::int32_t Most>
struct detail::dependency_value<state_between<T, Least, Most>> {
  using type = T;
};

// Where a keeper keeps numbers, each under a key of at most 15 characters. read() is nothing for a key that was
// never written, and write() says whether the number is stored: one that is not is written again after the next
// change.
template <class S>
concept kept_store = requires(S& store, const char* key, std::int32_t number) {
  { store.read(key) } -> std::same_as<std::optional<std::int32_t>>;
  { store.write(key, number) } -> std::same_as<bool>;
};

struct keep_options {
  duration rest = duration{2000};  // how long nothing kept has changed before it is written
};

namespace detail {

// What ESP-IDF's store takes, which is the shortest of the stores we know.
inline constexpr std::size_t longest_key = 15;

// One member of a settings struct, with its type gone. put() is false, and changes nothing, for a number the
// member may not hold.
struct kept_member {
  const char* key;
  bool (*holds)(std::int32_t number);
  std::int32_t (*now)(const void* settings);
  void (*put)(void* settings, std::int32_t number);
  watch_list& (*watchers)(const void* settings);
};

consteval std::string_view kept_text(std::meta::info member, std::string_view what) {
  return std::define_static_string("crui::keeper: `" + str(std::meta::identifier_of(member)) + "` " + str(what));
}

// The state that a member is, and whether it says what its number may be. A crui::state_between is read as itself,
// not as the state under it.
template <class T>
struct kept_state {
  static constexpr bool any = false;
};
template <class T, class O>
struct kept_state<state<T, O>> {
  static constexpr bool any = true;
  static constexpr bool ranged = false;
};
template <class T, std::int32_t Least, std::int32_t Most>
struct kept_state<state_between<T, Least, Most>> {
  static constexpr bool any = true;
  static constexpr bool ranged = true;
};

template <std::meta::info Member>
struct setting {
  using settings = [:std::meta::parent_of(Member):];
  using source = [:std::meta::type_of(Member):];
  using value = typename source::value_type;
  static_assert(kept_number<value> || std::same_as<value, bool> || std::is_enum_v<value>,
                kept_text(Member, "holds a text, a colour or a length, and a store keeps numbers. Keep what it is made "
                                  "from: a number, a bool or an enum."));
  static_assert(!kept_number<value> || kept_state<source>::ranged,
                kept_text(Member, "is a number with no range, so a wrong number in the store could not be told from a "
                                  "right one. Say what it may be: crui::state_between<crui::counter, 0, 100>."));
  static_assert(std::meta::identifier_of(Member).size() <= longest_key,
                kept_text(Member, "has a name of more than 15 characters, and its name is the key of the store. Give it "
                                  "a shorter one."));

  static bool holds(std::int32_t number) {
    if constexpr (std::same_as<value, bool>) {
      return number == 0 || number == 1;
    } else if constexpr (std::is_enum_v<value>) {
      template for (constexpr auto e : std::define_static_array(std::meta::enumerators_of(^^value)))
        if (static_cast<std::int32_t>([:e:]) == number) return true;
      return false;
    } else {
      return source::may_be(number);
    }
  }
  static const source& of(const void* set) { return static_cast<const settings*>(set)->[:Member:]; }
  static std::int32_t now(const void* set) { return detail::number_of(of(set).get()); }
  static void put(void* set, std::int32_t number) {
    static_cast<settings*>(set)->[:Member:].set(value_of_number<value>(number));
  }
  static watch_list& watchers(const void* set) { return graph_access::watchers(of(set)); }
};

template <std::meta::info Member>
consteval kept_member member_of_settings() {
  if constexpr (!kept_state<typename [:std::meta::type_of(Member):]>::any) {
    static_assert(false, kept_text(Member, "is no crui::state. A struct of settings holds states only: "
                                           "crui::state<crui::counter> volume{crui::counter{40}};"));
    return {};
  } else {
    using k = setting<Member>;
    return {.key = std::define_static_string(std::meta::identifier_of(Member)),
            .holds = &k::holds,
            .now = &k::now,
            .put = &k::put,
            .watchers = &k::watchers};
  }
}

template <class S>
inline constexpr auto settings_members =
    std::define_static_array(std::meta::nonstatic_data_members_of(^^S, std::meta::access_context::unchecked()));

template <class S>
inline constexpr auto kept_members = []<std::size_t... I>(std::index_sequence<I...>) {
  return std::array<kept_member, sizeof...(I)>{member_of_settings<settings_members<S>[I]>()...};
}(std::make_index_sequence<settings_members<S>.size()>{});

struct store_calls {
  void* store;
  std::optional<std::int32_t> (*read)(void* store, const char* key);
  bool (*write)(void* store, const char* key, std::int32_t number);
};

class keep_core;

struct kept_node : watch_node {
  keep_core* core = nullptr;
  std::int32_t stored = 0;  // what the store has, or the default it has nothing better for
};

// The keeper without the type of its settings.
class keep_core {
  void* settings_;
  store_calls store_;
  std::span<const kept_member> members_;
  std::span<kept_node> nodes_;
  lv_timer_t* rest_;

  static void changed(watch_node& node) { static_cast<kept_node&>(node).core->wait(); }

  static void rested(lv_timer_t* timer) {
    lv_timer_pause(timer);
    static_cast<keep_core*>(lv_timer_get_user_data(timer))->save();
  }

  // Every change starts the rest again. Without a timer nothing would write later, so the change is written now.
  void wait() {
    if (rest_ == nullptr) return static_cast<void>(save());
    lv_timer_reset(rest_);
    lv_timer_resume(rest_);
  }

  void read(const kept_member& member) {
    const std::optional<std::int32_t> number = store_.read(store_.store, member.key);
    if (number && member.holds(*number)) member.put(settings_, *number);
  }

 public:
  keep_core(void* settings, store_calls store, std::span<const kept_member> members, std::span<kept_node> nodes,
            duration rest)
      : settings_{settings}, store_{store}, members_{members}, nodes_{nodes},
        rest_{lv_timer_create(&rested, rest.ms, this)} {
    if (rest_ != nullptr) lv_timer_pause(rest_);
    for (std::size_t i = 0; i < members_.size(); ++i) {
      read(members_[i]);
      nodes_[i].core = this;
      nodes_[i].stored = members_[i].now(settings_);
      nodes_[i].changed = &changed;
      members_[i].watchers(settings_).append(nodes_[i]);
    }
  }
  keep_core(const keep_core&) = delete;
  keep_core& operator=(const keep_core&) = delete;
  ~keep_core() {
    save();
    for (kept_node& node : nodes_) watch_list::remove(node);
    if (rest_ != nullptr) lv_timer_delete(rest_);
  }

  bool save() {
    bool all = true;
    for (std::size_t i = 0; i < members_.size(); ++i) {
      const std::int32_t now = members_[i].now(settings_);
      if (now == nodes_[i].stored) continue;
      contract_assert(members_[i].holds(now));  // a value outside its range would not be read back
      if (store_.write(store_.store, members_[i].key, now))
        nodes_[i].stored = now;
      else
        all = false;
    }
    return all;
  }
};

}  // namespace detail

// Keeps every state of a struct of settings in a store. See the top of this file.
template <class S>
  requires detail::included<"crui/keep.hpp">
class keeper<S> {
  static_assert(std::is_aggregate_v<S> && !detail::settings_members<S>.empty(),
                "crui::keeper keeps a struct whose members are states: struct settings { crui::state<bool> "
                "muted{false}; }; constinit settings set; crui::keeper keeps{store, set};");

  std::array<detail::kept_node, detail::settings_members<S>.size()> nodes_{};  // before the core, which links them
  detail::keep_core core_;

 public:
  // The store and the settings outlive the keeper.
  template <kept_store Store>
  keeper(Store& store, S& settings, keep_options options = {})
      : core_{&settings,
              {.store = &store,
               .read = [](void* s, const char* key) { return static_cast<Store*>(s)->read(key); },
               .write = [](void* s, const char* key,
                           std::int32_t number) { return static_cast<Store*>(s)->write(key, number); }},
              detail::kept_members<S>,
              nodes_,
              options.rest} {}

  // Writes at once what has changed. False if the store refused some of it: that is written after the next change.
  bool save() { return core_.save(); }
};

template <class Store, class S>
keeper(Store&, S&) -> keeper<S>;
template <class Store, class S>
keeper(Store&, S&, keep_options) -> keeper<S>;

}  // namespace crui
