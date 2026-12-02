#pragma once

// The pages of the panel. Each page's file defines its crui::page, and the shell shows it with
// crui::shown: a page that is not shown has no widgets.

#include <crui/crui.hpp>
#include <crui/shown.hpp>

namespace printer {

//! [pages]
// The pages, each defined in its own file as crui::page_of<ui>: the shell shows them with
// crui::shown, and none of their trees is compiled in the shell.
extern const crui::page home_page;
extern const crui::page settings_page;
extern const crui::page ink_page;
extern const crui::page print_page;
extern const crui::page scan_page;
extern const crui::page copy_page;
extern const crui::page usb_page;
//! [pages]

}  // namespace printer
