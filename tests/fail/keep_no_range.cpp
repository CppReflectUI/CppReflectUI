#include <crui/crui.hpp>
#include <crui/keep.hpp>

#include "keep_store.hpp"

// A number says what it may be, or a wrong one in the store could not be told.
struct settings {
  crui::state<crui::counter> volume{crui::counter{40}};
};
constinit settings set;
crui::keeper keeps{store, set};
