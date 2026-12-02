#pragma once

// Editor stub of crui/but.hpp: the enumerators that something made from an enum leaves out.

namespace crui {

/// The enumerators left out: `crui::options_of<quality, crui::but<quality::draft>>` and
/// `crui::for_each<subpage, crui::but<subpage::none>>(part)`.
template <auto... Values>
struct but {};

}  // namespace crui
