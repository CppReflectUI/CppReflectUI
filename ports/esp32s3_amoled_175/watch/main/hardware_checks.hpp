// The checks of the board's own parts, for the test image: each is a scenario that says what it did, so the
// report's tool reads them as it reads the watch's.
#pragma once

#include <crui/task.hpp>

#include <string_view>

namespace hardware {

// Every check that makes no sound, one after another. Each starts the part it checks; nothing of them runs
// before this is called.
crui::task<> check_the_parts(void (*say)(std::string_view line));

}  // namespace hardware
