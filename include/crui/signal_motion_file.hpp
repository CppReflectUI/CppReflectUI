#pragma once

// Signal's motion file, embedded once for crui/signal.hpp, whose theme reads the press of a button from it, and for
// crui/signal_motion.hpp, which reads it all. Not a header for programs.

namespace crui::signal::detail {

constexpr char motion_json[] = {
#embed "signal/motion.json"
    , 0};

}  // namespace crui::signal::detail
