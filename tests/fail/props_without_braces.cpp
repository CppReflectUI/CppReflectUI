#include <crui/crui.hpp>

// Without braces the members of p would hold whatever was in memory, and each
// member says whether it is set. `crui::props<"arc"> p{};` is the way.
crui::props<"arc"> p;
