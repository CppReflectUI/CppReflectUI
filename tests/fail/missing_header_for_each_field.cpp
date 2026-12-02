// crui/crui.hpp alone: the error names the header of the name (crui/detail/missing.hpp).
#include <crui/crui.hpp>

struct row {
  int a;
};
constexpr auto parts = crui::for_each_field<row>([]<auto F> { return crui::label(); });
