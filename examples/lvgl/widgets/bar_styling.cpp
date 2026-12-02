#include "widgets.hpp"

namespace {

using namespace widgets;
using namespace crui::units;

// A dark track with a thin border.
constexpr auto track = crui::style({
                         .bg_color = tok.bar.track.fill,
                         .bg_opa   = tok.opacity.opaque,
                         .radius   = tok.bar.track.radius,
                       }) |
                       tok.bar.track.border;

// An indicator that goes from green to cyan, with a tight glow.
constexpr auto indicator = crui::style({
                             .bg_color      = tok.bar.indicator.from,
                             .bg_grad_color = tok.bar.indicator.to,
                             .bg_grad_dir   = "hor",
                             .bg_opa        = tok.opacity.opaque,
                             .radius        = tok.bar.indicator.radius,
                             .shadow_opa    = opacity_step(180),
                           }) |
                           tok.bar.indicator.shadow;

constexpr auto ui = crui::group(
  {.flex_flow = "column", .style = centered | crui::style({.pad_row = tok.gap.xl})},
  // A tall bar with a named style for each part.
  crui::bar({
    .max_value       = 100,
    .min_value       = 0,
    .size            = {90 * pct, 22 * px},
    .value           = {65, false},
    .style           = track,
    .style_indicator = indicator,
  }),
  // A thin, flat bar with a style written in place.
  crui::bar({
    .max_value = 100,
    .min_value = 0,
    .size      = {90 * pct, 10 * px},
    .value     = {35, false},
    .style     = crui::style({
                   .bg_color = tok.bar.flat.fill,
                   .bg_opa   = tok.opacity.opaque,
                   .radius   = tok.bar.flat.radius,
             }) |
             tok.bar.flat.border,
  })
);

}  // namespace

void widgets::bar_styling(crui::obj screen) { crui::place<ui>(screen); }
