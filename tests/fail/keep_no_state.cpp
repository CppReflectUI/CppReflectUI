#include <crui/crui.hpp>
#include <crui/keep.hpp>

#include "keep_store.hpp"

// A member that is no state cannot be followed.
struct settings {
  int volume = 40;
};
constinit settings set;
crui::keeper keeps{store, set};
