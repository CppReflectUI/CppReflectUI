// crui/crui.hpp alone: the error names the header of the name (crui/detail/missing.hpp).
#include <crui/crui.hpp>

enum class mode { a, b };
constexpr auto parts = crui::for_each<mode>([]<mode M> { return crui::label(); });
