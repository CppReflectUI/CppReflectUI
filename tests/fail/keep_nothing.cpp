#include <crui/crui.hpp>
#include <crui/keep.hpp>

#include "keep_store.hpp"

// A struct with nothing to keep.
struct settings {};
constinit settings set;
crui::keeper keeps{store, set};
