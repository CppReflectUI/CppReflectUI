#include <crui/crui.hpp>
#include <crui/keep.hpp>

#include "keep_store.hpp"

// A text is a pointer, and its address means nothing after a restart.
struct settings {
  crui::state<const char*> name{"home"};
};
constinit settings set;
crui::keeper keeps{store, set};
