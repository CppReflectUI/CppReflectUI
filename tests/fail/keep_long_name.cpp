#include <crui/crui.hpp>
#include <crui/keep.hpp>

#include "keep_store.hpp"

// The name is the key, and a store takes 15 characters.
struct settings {
  crui::state<bool> notifications_on{true};
};
constinit settings set;
crui::keeper keeps{store, set};
