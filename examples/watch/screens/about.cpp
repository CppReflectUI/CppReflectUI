// About the watch: what it is, the day, and how many messages of the phone it holds.
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../messages.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>

namespace watch {
namespace {

using namespace crui::units;

//! [about]
constexpr auto about = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down}, now,
  crui::group(
    {.style = crui::look<"safe">},
    crui::label({.text = "ABOUT", .style = crui::look<"muted"> | label_text}),
    crui::label({.text = "REFLECTWATCH", .style = title_text}),
    crui::label({.text = "CppReflectUI on LVGL", .style = caption_text}),
    crui::label({.text = crui::bind(date), .style = crui::look<"muted"> | label_text}),
    crui::label({.text = crui::bind(messages.count(), "MESSAGES {}"), .style = label_text})
  )
);
//! [about]

}  // namespace

constinit const crui::page about_page = crui::page_of<about>;

}  // namespace watch
