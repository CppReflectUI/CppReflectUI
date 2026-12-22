#pragma once

// Pictures laid in one collage, placed, sized and turned together: the tiles of a map, a plan with markers.
// crui::collage is a child that paints the widget holding it, as crui::painted is, and the program says where
// each picture lies instead of writing a paint function:
//
//   constinit crui::collage_pictures<2> pictures;
//   constinit crui::state zoom{crui::scale{256}};
//
//   pictures.put_repeated(0, ground, {0, 0});   // under all, in every direction
//   pictures.put(1, tile, {-128, -128});        // its top left corner, from the collage's point (0, 0)
//
//   crui::group({.size = {466 * px, 466 * px}},
//     crui::collage({.scale = crui::bind(zoom)}, pictures))
//
// The collage's point (0, 0) lies at the middle of the widget, moved by .x and .y, and .scale and .turn size and
// turn the collage about it. Slot 0 is drawn first. A change of a state or of the pictures draws the widget
// again. The library works out how to read the pictures from the settings' hardware section.
// Declare the pictures at namespace scope: the tree and every slot keep addresses.

#include <crui/detail/missing.hpp>
#include <crui/detail/settings.hpp>
#include <crui/painted.hpp>
#include <crui/state.hpp>

#include <lvgl/lvgl.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/collage.hpp"> = true;

// One picture on a collage; a slot that shows none is all zeros, so the program places the slots with its zeros.
struct collage_slot {
  source_pixels from;
  point at;
  bool shown;
  bool repeat;
};
}  // namespace crui::detail

namespace crui {

// The pictures of a crui::collage, a fixed number of slots that the program fills. A slot keeps the address of
// its picture's pixels, so the picture must stay while it is shown.
template <std::size_t N>
  requires detail::collage_slots<N> && detail::included<"crui/collage.hpp">
class collage_pictures<N> {
  // Named through N: a state names crui::cfg, which a project may set after this header.
  using revision_state =
      state<counter, typename detail::settings<std::integral_constant<std::size_t, N>>::tag>;

 public:
  collage_pictures() = default;
  collage_pictures(const collage_pictures&) = delete("a crui::collage keeps the address of its pictures");
  collage_pictures& operator=(const collage_pictures&) = delete("a crui::collage keeps the address of its pictures");

  // Shows `picture` in `slot`, its top left corner at `at` of the collage.
  template <int Width, int Height>
  void put(std::size_t slot, const pixels<Width, Height>& picture, point at) pre(slot < N) {
    place(slot, picture, at, false);
  }
  template <int Width, int Height>
  void put(std::size_t, const pixels<Width, Height>&&, point) =
    delete("the collage keeps the address of the picture: it must outlive the call");

  // The same, the picture going on in every direction.
  template <int Width, int Height>
  void put_repeated(std::size_t slot, const pixels<Width, Height>& picture, point at) pre(slot < N) {
    place(slot, picture, at, true);
  }
  template <int Width, int Height>
  void put_repeated(std::size_t, const pixels<Width, Height>&&, point) =
    delete("the collage keeps the address of the picture: it must outlive the call");

  void hide(std::size_t slot) pre(slot < N) {
    slots_[slot].shown = false;
    changed();
  }

  // Draws the collage again: call it when the pixels of a shown picture have changed.
  void changed() {
    drawn_ = counter{static_cast<std::int32_t>(static_cast<std::uint32_t>(drawn_.get().value) + 1U)};
  }

  // What a collage follows and reads.
  constexpr const revision_state& revision() const { return drawn_; }
  const std::array<detail::collage_slot, N>& slots() const { return slots_; }

 private:
  template <int Width, int Height>
  void place(std::size_t slot, const pixels<Width, Height>& picture, point at, bool repeat) {
    static_assert(Width <= detail::most_copied_pixels && Height <= detail::most_copied_pixels,
                  "crui::collage shows a picture of at most 32767 pixels a side");
    slots_[slot] = {{picture.rows().data(), pixels<Width, Height>::stride(), Width, Height}, at, true, repeat};
    changed();
  }

  std::array<detail::collage_slot, N> slots_{};
  revision_state drawn_{counter{0}};
};

namespace detail {

template <class T>
inline constexpr std::string_view collage_follows_what{};
template <>
inline constexpr std::string_view collage_follows_what<crui::scale> =
    "crui: the .scale of a crui::collage follows a size, a crui::scale. Bind a state of one: "
    "`constinit crui::state zoom{crui::scale{256}};`, then .scale = crui::bind(zoom).";
template <>
inline constexpr std::string_view collage_follows_what<crui::decidegrees> =
    "crui: the .turn of a crui::collage follows tenths of a degree, a crui::decidegrees. Bind a state of one: "
    "`constinit crui::state heading{crui::decidegrees{0}};`, then .turn = crui::bind(heading).";
template <>
inline constexpr std::string_view collage_follows_what<length> =
    "crui: the .x and .y of a crui::collage follow how far it is moved, a length. Bind a state of one: "
    "`constinit crui::state pan{0 * crui::px};`, then .x = crui::bind(pan).";

// A binding of an option of a collage: of another type it says what to bind.
template <class T>
struct collage_follows {
  binding<T> bound{};

  constexpr collage_follows() = default;
  template <class U>
  constexpr collage_follows(binding<U> b) : bound{b.source, b.ops} {
    static_assert(std::same_as<U, T>, collage_follows_what<T>);
  }
};

}  // namespace detail

// Where a collage lies: its point (0, 0) at the widget's middle moved by .x and .y, sized and turned about it.
struct collage_options {
  detail::collage_follows<crui::scale> scale{};
  detail::collage_follows<crui::decidegrees> turn{};
  detail::collage_follows<length> x{};
  detail::collage_follows<length> y{};
};

}  // namespace crui

namespace crui::detail {

// The number a bound state holds, or `unset` when none is bound.
template <class T>
std::int32_t number_of(const collage_follows<T>& option, std::int32_t unset) {
  const binding<T>& b = option.bound;
  return b.source != nullptr ? b.ops().number(b.source) : unset;
}

template <std::size_t N>
struct collage_node {
  collage_options options;
  const collage_pictures<N>* pictures;

  template <const auto& Tree, std::size_t... Path>
  struct storage {
    static constexpr std::size_t followed = 5;  // the four states and the pictures
    lv_obj_t* widget = nullptr;
    std::array<dependency_node, followed> nodes{};

    storage() = default;
    storage(const storage&) = delete;
    storage& operator=(const storage&) = delete;
    ~storage() {
      for (dependency_node& node : nodes) watch_list::remove(node);
    }

    static void changed(watch_node& node) {
      lv_obj_invalidate(static_cast<storage*>(static_cast<dependency_node&>(node).owner)->widget);
    }

    void follow(watch_list& list, dependency_node& node) {
      node.changed = &changed;
      node.owner = this;
      list.append(node);
    }

    template <class T>
    void follow(const collage_follows<T>& option, dependency_node& node) {
      const binding<T>& b = option.bound;
      if (b.source != nullptr) follow(b.ops().watchers(b.source), node);
    }

    static void draw(lv_event_t* e) {
      const auto& node = descend<Path...>(Tree);
      const std::size_t cache = project<typename settings<storage>::tag>.hardware.data_cache.value;
      paint_band(e, [&](const pixel_band& band) {
        const point at{band.width / 2 + number_of(node.options.x, 0), band.height / 2 + number_of(node.options.y, 0)};
        const crui::scale grown{number_of(node.options.scale, LV_SCALE_NONE)};
        const crui::decidegrees turn{number_of(node.options.turn, 0)};
        for (const collage_slot& slot : node.pictures->slots()) {
          if (!slot.shown) continue;
          const placement where{at, {-slot.at.x, -slot.at.y}, grown, turn, slot.repeat};
          copy_band(band, slot.from, where, strip_width(cache, slot.from.stride, where, band.right - band.left));
        }
      });
    }
  };

  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, build_state& st) {
    auto& s = storage_of<Tree, Path...>(st);
    const auto& node = descend<Path...>(Tree);
    s.widget = parent;
    s.follow(node.options.scale, s.nodes[0]);
    s.follow(node.options.turn, s.nodes[1]);
    s.follow(node.options.x, s.nodes[2]);
    s.follow(node.options.y, s.nodes[3]);
    s.follow(graph_access::watchers(node.pictures->revision()), s.nodes[4]);
    if (lv_obj_add_event_cb(parent, &s.draw, LV_EVENT_DRAW_MAIN_END, &s) == nullptr) st.ok = false;
    lv_obj_invalidate(parent);
    return parent;
  }
};

template <std::size_t N>
inline constexpr bool is_structural<collage_node<N>> = true;

}  // namespace crui::detail

namespace crui {

// Shows the pictures in one collage in the widget that holds it: see the top of this file.
template <std::size_t N>
constexpr detail::collage_node<N> collage(collage_options options, const collage_pictures<N>& pictures) {
  return {options, &pictures};
}
template <std::size_t N>
void collage(collage_options, const collage_pictures<N>&&) =
  delete("crui::collage keeps the address of its pictures: declare them at namespace scope");

}  // namespace crui
