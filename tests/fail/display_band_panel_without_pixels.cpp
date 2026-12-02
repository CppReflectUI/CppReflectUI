#include <crui/crui.hpp>
crui::band<320, 240, 24> band;
void changed(crui::area);
void f(crui::application& app) { crui::display display{app, band, &changed}; }
