#include <crui/crui.hpp>
enum class mode { off, eco };
static_assert(crui::match(static_cast<mode>(7))(crui::is<mode::off>.then([] { return 0; }),
                                              crui::is<mode::eco>.then([] { return 1; })) == 0);
