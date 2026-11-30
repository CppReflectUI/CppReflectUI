#pragma once

// Signal's motion file, embedded once for lv/signal.hpp, whose theme reads the press of a button from it, and for
// lv/signal_motion.hpp, which reads it all. Not a header for programs.

namespace lv::signal::detail {

constexpr char motion_json[] = {
#embed "signal/motion.json"
    , 0};

}  // namespace lv::signal::detail
