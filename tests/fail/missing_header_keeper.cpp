// crui/crui.hpp alone: the error names the header of the name (crui/detail/missing.hpp).
#include <crui/crui.hpp>

struct settings {
  crui::state<bool> muted{false};
};
constinit settings set;
int store = 0;
crui::keeper keeps{store, set};
