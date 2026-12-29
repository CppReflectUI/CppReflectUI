#pragma once

// What the machine promises its user, and the journeys that verify it (docs/features.md).

#include "journeys.hpp"

#include <crui/features.hpp>

namespace coffee {

struct features {
  struct drinks {
    static constexpr crui::feature about{
      .title = "Choosing a drink", .tells = "The machine offers four drinks, each with its price."
    };
    static constexpr crui::use_case choose{.says = "A tap on a drink chooses it"};
    static constexpr crui::use_case next{.says = "NEXT goes on to your cup"};
  };
  struct cup {
    static constexpr crui::feature about{
      .title = "Your cup", .tells = "Set how strong the coffee is and how much of it you get."
    };
    static constexpr crui::use_case adjust{.says = "Plus and minus set the strength and the size"};
    static constexpr crui::edge_case limits{.says = "A strength or a size stops at its limit"};
    static constexpr crui::use_case back{.says = "A swipe to the right goes back to the drinks"};
  };
  struct brewing {
    static constexpr crui::feature about{
      .title = "Brewing", .tells = "The machine brews your cup and tells you when it is ready."
    };
    static constexpr crui::use_case serve{.says = "BREW brews the cup and the machine says READY"};
    static constexpr crui::use_case home{.says = "The drinks come back by themselves afterwards"};
    static constexpr crui::use_case cancel{.says = "A finger held on the ring stops the brewing"};
    static constexpr crui::edge_case lifted{.says = "A finger lifted sooner stops nothing"};
    static constexpr crui::edge_case swipe{.says = "A swipe while the cup brews does nothing"};
  };
  struct service {
    static constexpr crui::feature about{
      .title = "Service", .tells = "The settings of the machine, the dark screen among them."
    };
    static constexpr crui::use_case open{.says = "The gear opens the service page"};
    static constexpr crui::use_case dark{.says = "DARK turns the screen dark, and DAY back"};
  };
};

struct journeys {
  static constexpr crui::journey<&choose_a_drink, features::drinks::choose, features::drinks::next>
    choose_drink{.title = "Choosing a cappuccino"};
  static constexpr crui::journey<&set_the_cup, features::cup::adjust, features::cup::back> set_cup{
    .title = "A stronger, larger cup"
  };
  static constexpr crui::journey<&meet_the_limits, features::cup::limits> limits{
    .title = "As strong and as small as it gets"
  };
  static constexpr crui::journey<&brew_a_cup, features::brewing::serve, features::brewing::home>
    brew{.title = "An espresso, to the end"};
  static constexpr crui::journey<
    &stop_a_brewing, features::brewing::cancel, features::brewing::lifted>
    stop_brewing{.title = "Stopping a brewing"};
  static constexpr crui::journey<&swipe_while_it_brews, features::brewing::swipe> swipe_brewing{
    .title = "A swipe while it brews"
  };
  static constexpr crui::journey<&open_the_service_page, features::service::open> open_service{
    .title = "Opening the service page"
  };
  static constexpr crui::journey<&turn_the_screen_dark, features::service::dark> dark_screen{
    .title = "A dark screen"
  };
};

static_assert(crui::every_case_is_verified<features, journeys>());

}  // namespace coffee
