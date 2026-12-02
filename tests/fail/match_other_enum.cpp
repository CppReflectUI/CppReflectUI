#include <crui/crui.hpp>
enum class page { home, settings };
enum class look { light, dark };
int f(page p) { return crui::match(p)(crui::is<look::light>.then([] { return 0; }), crui::otherwise.then([] { return 1; })); }
