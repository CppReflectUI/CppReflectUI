#pragma once

// The enumerators that something made from an enum leaves out:
//   crui::options_of<quality, crui::but<quality::draft>>
//   crui::for_each<subpage, crui::but<subpage::none>>(part)
// It is in a header of its own, below crui/values.hpp: a list of options needs it, and crui/repeat.hpp
// includes the whole tree.

namespace crui {

template <auto... Values>
struct but {};

}  // namespace crui
