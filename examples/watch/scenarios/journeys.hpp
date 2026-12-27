#pragma once

// What the watch does for its wearer, and the journeys that verify it. The compiler reads both: a case that
// no journey verifies stops the build of the scenarios, and a journey names its cases as objects, so a case
// that is renamed or taken away does not compile.
//
// The applications are declared so far. The other scenarios are still lists in their files
// (scenarios.hpp), and move here feature by feature.

#include "scenarios.hpp"

#include <crui/features.hpp>
#include <crui/scenario.hpp>
#include <crui/task.hpp>

namespace watch {

struct features {
  struct launcher {
    static constexpr crui::feature about{
      .title = "The applications",
      .tells =
        "A swipe up from the bottom edge shows the watch's applications on a grid. "
        "The one at the centre is the choice, and a press of the bezel opens it."
    };
    static constexpr crui::use_case opens{
      .says = "A swipe up from the bottom edge shows the applications"
    };
    static constexpr crui::use_case pull{
      .says = "A pull of the grid brings the next application to the centre"
    };
    static constexpr crui::use_case bezel{
      .says = "A step of the bezel brings the next application to the centre"
    };
    static constexpr crui::use_case tap{.says = "A tap on a tile brings it to the centre"};
    static constexpr crui::use_case flick{.says = "A flick carries the grid two applications on"};
    static constexpr crui::use_case follows{
      .says = "The grid stays under the finger that drags it"
    };
    static constexpr crui::use_case press{
      .says = "A press of the bezel opens the application at the centre"
    };
    static constexpr crui::use_case leave{
      .says = "A swipe down from the top edge goes back to the face"
    };
    static constexpr crui::edge_case tile_edge{
      .says = "A tap on the edge of a tile counts for that tile"
    };
    static constexpr crui::edge_case outside{
      .says = "A finger at the top edge, outside the grid, moves nothing"
    };
    static constexpr crui::edge_case resting{
      .says = "A finger that rests on a tile moves and opens nothing"
    };
    static constexpr crui::edge_case turns{
      .says = "A drag that turns goes the way of the finger, not to a side"
    };
    static constexpr crui::edge_case memory{
      .says = "Dragging the grid again and again uses no more memory"
    };
  };
};

namespace scenarios {

// The applications (launcher.cpp, launcher_finger.cpp).
crui::task<> an_application_comes_to_the_centre(crui::scenario&, stage);
crui::task<> a_pull(crui::scenario&, stage);
crui::task<> a_flick(crui::scenario&, stage);
crui::task<> open_and_leave(crui::scenario&, stage);
crui::task<> a_resting_finger_moves_nothing(crui::scenario&, stage);
crui::task<> the_grid_follows_the_finger(crui::scenario&, stage);
crui::task<> the_grid_goes_the_way_of_the_finger(crui::scenario&, stage);
crui::task<> a_tap_brings_a_tile_to_the_centre(crui::scenario&, stage);
crui::task<> dragging_keeps_no_memory(crui::scenario&, stage);

}  // namespace scenarios

struct journeys {
  using the = features::launcher;

  static constexpr crui::journey<
    &scenarios::an_application_comes_to_the_centre, the::opens, the::pull, the::bezel,
    the::tile_edge>
    launcher_choice{.title = "An application comes to the centre"};
  static constexpr crui::journey<&scenarios::a_pull, the::pull, the::outside> launcher_pull{
    .title = "A pull of the grid"
  };
  static constexpr crui::journey<&scenarios::a_flick, the::flick> launcher_flick{
    .title = "A flick of the grid",
    .place = crui::on_desk<"the flick lasts 50 ms, and a frame of the board takes 30 to 45 ms">
  };
  static constexpr crui::journey<&scenarios::open_and_leave, the::press, the::opens, the::leave>
    launcher_open_and_leave{.title = "A press opens the choice and swipes leave"};
  static constexpr crui::journey<
    &scenarios::a_resting_finger_moves_nothing, the::resting, the::follows>
    launcher_resting_finger{.title = "A resting finger moves nothing"};
  static constexpr crui::journey<&scenarios::the_grid_follows_the_finger, the::follows>
    launcher_follows_finger{.title = "The grid follows the finger"};
  static constexpr crui::journey<&scenarios::the_grid_goes_the_way_of_the_finger, the::turns>
    launcher_finger_way{.title = "The grid goes the way of the finger"};
  static constexpr crui::journey<&scenarios::a_tap_brings_a_tile_to_the_centre, the::tap>
    launcher_tap{.title = "A tap brings a tile to the centre"};
  static constexpr crui::journey<&scenarios::dragging_keeps_no_memory, the::memory> launcher_memory{
    .title = "Dragging keeps no memory"
  };
};

}  // namespace watch
