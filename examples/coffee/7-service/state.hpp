#pragma once

// What several screens share: the reader's choices, where the machine is, and what the screens say
// of the chosen drink. A value that one screen alone uses lives in that screen's file.

#include <crui/crui.hpp>
#include <crui/signal.hpp>

#include <mp-units/systems/si.h>

#include <array>
#include <cstddef>
#include <utility>

//! [themes]
// The looks that the display changes between: the compiler checks with each that every text can be read.
template <>
inline constexpr auto crui::display_themes<crui::override> =
  crui::themes_of<crui::signal::day, crui::signal::dark>;
//! [themes]

namespace coffee {

//! [state]
// What the reader chooses: the drink, the strength from 1 to 5, and the size in millilitres.
enum class drink { espresso, lungo, cappuccino, latte };

struct strength {
  int value;
};

inline constexpr strength mildest{1};
inline constexpr strength strongest{5};

inline constexpr auto ml = mp_units::si::milli<mp_units::si::litre>;
using millilitres        = decltype(40 * ml);

struct cup_sizes {
  millilitres least, usual, most;
};
inline constexpr cup_sizes sizes[] = {
  {20 * ml, 40 * ml, 60 * ml},
  {80 * ml, 110 * ml, 150 * ml},
  {140 * ml, 180 * ml, 240 * ml},
  {180 * ml, 240 * ml, 300 * ml},
};

constexpr cup_sizes sizes_of(drink d) { return sizes[std::to_underlying(d)]; }

inline constinit crui::state chosen{drink::espresso};
inline constinit crui::state bold{strength{3}};
inline constinit crui::state cup{sizes_of(drink::espresso).usual};
//! [state]

//! [screens]
// Where the machine is: one page for each screen, and a button that goes to one. The service page
// comes before the drinks, as it lies above them: the gear and a swipe down open it.
enum class screen { service, drinks, your_cup, brewing, enjoy };

inline constinit crui::state<screen> current{screen::drinks};

template <screen To>
void go() {
  current = To;
}
//! [screens]

//! [mode]
// Day or dark: the display follows it, and so does every look with a colour.
inline constinit crui::state mode{crui::signal::mode::day};
//! [mode]

//! [said]
// What the screens say of the chosen drink, in the order of the enum.
inline constexpr const char* names[]       = {"ESPRESSO", "LUNGO", "CAPPUCCINO", "LATTE"};
inline constexpr const char* drink_names[] = {"Espresso", "Lungo", "Cappuccino", "Latte"};
inline constexpr const char* prices[]      = {"2.20", "2.40", "3.10", "3.40"};
inline constexpr std::array strength_names{"Mild", "Light", "Medium", "Strong", "Intense"};

constexpr std::size_t step_of(strength s) {
  return static_cast<std::size_t>(s.value - mildest.value);
}

inline constinit crui::computed name{[](drink d) { return names[std::to_underlying(d)]; }, chosen};
inline constinit crui::computed drink_name{
  [](drink d) { return drink_names[std::to_underlying(d)]; }, chosen
};
inline constinit crui::computed price{
  [](drink d) { return prices[std::to_underlying(d)]; }, chosen
};
inline constinit crui::computed strength_name{
  [](strength s) { return strength_names[step_of(s)]; }, bold
};
//! [said]

}  // namespace coffee
