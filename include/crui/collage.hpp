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
//
// When the pictures are known where the tree is written, they are its children instead, each written as a
// crui::image, the first drawn first. LVGL gets no image widget: the collage copies their pixels itself.
//
//   crui::collage({.scale = crui::bind(zoom)},
//     crui::image({.inner_align = "tile", .src = crui::bind(ground)}),
//     crui::image({.src = crui::bind(tile), .x = -128 * crui::px, .y = -128 * crui::px}),
//     crui::image({.hidden = crui::bind(lost), .src = crui::bind(marker), .x = crui::bind(marker_x)}))
//
// .x and .y are the picture's top left corner from the collage's point (0, 0), and .inner_align = "tile" makes
// it go on in every direction. .src is a crui::pixels; .x, .y and .hidden are constants or follow states. A
// change of a followed state, or tile.changed(), draws the widget again.

#include <crui/detail/missing.hpp>
#include <crui/detail/settings.hpp>
#include <crui/painted.hpp>
#include <crui/pixels.hpp>
#include <crui/state.hpp>

#include <lvgl/lvgl.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <string>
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

namespace crui::detail {
inline constexpr std::string_view collage_too_large = "crui::collage shows a picture of at most 32767 pixels a side";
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
                  detail::collage_too_large);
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

// ---- what both forms draw and follow -----------------------------------------------------------------
//
// Templates, though nothing varies: a file that includes this header and shows no collage instantiates nothing.

// Where the collage lies on a band of its widget.
struct collage_frame {
  point at;
  crui::scale grown;
  crui::decidegrees turn;
  std::size_t cache;  // the chip's data cache, from the settings
};

template <class Options>
collage_frame framed(const pixel_band& band, const Options& options, std::size_t cache) {
  return {{band.width / 2 + number_of(options.x, 0), band.height / 2 + number_of(options.y, 0)},
          {number_of(options.scale, LV_SCALE_NONE)},
          {number_of(options.turn, 0)},
          cache};
}

// One picture into the band: `from`, its top left corner at `place` of the collage.
inline void copy_piece(const pixel_band& band, const collage_frame& frame, const source_pixels& from, point place,
                       bool repeat) {
  const placement where{frame.at, {-place.x, -place.y}, frame.grown, frame.turn, repeat};
  copy_band(band, from, where, strip_width(frame.cache, from.stride, where, band.right - band.left));
}

// A widget that a collage paints, and the watchers that draw it again.
struct collage_widget {
  lv_obj_t* widget = nullptr;

  static void changed(watch_node& node) {
    lv_obj_invalidate(static_cast<collage_widget*>(static_cast<dependency_node&>(node).owner)->widget);
  }

  void follow(watch_list& list, dependency_node& node) {
    node.changed = &changed;
    node.owner = this;
    list.append(node);
  }

  // The state behind `source`, with the next node of `free`; a constant has none.
  void follow(const void* source, source_ops_fn ops, dependency_node*& free) {
    if (source != nullptr) follow(ops().watchers(source), *free++);
  }

  template <class T>
  void follow(const collage_follows<T>& option, dependency_node*& free) {
    follow(option.bound.source, option.bound.ops, free);
  }

  template <class Options>
  void follow_options(const Options& options, dependency_node*& free) {
    follow(options.scale, free);
    follow(options.turn, free);
    follow(options.x, free);
    follow(options.y, free);
  }

  // Draws the widget with `draw` from now on. False when LVGL had no memory for that.
  bool paint_with(lv_obj_t* parent, lv_event_cb_t draw) {
    widget = parent;
    lv_obj_invalidate(parent);
    return lv_obj_add_event_cb(parent, draw, LV_EVENT_DRAW_MAIN_END, this) != nullptr;
  }
};

template <std::size_t N>
struct collage_node {
  collage_options options;
  const collage_pictures<N>* pictures;

  template <const auto& Tree, std::size_t... Path>
  struct storage : collage_widget {
    static constexpr std::size_t followed = 5;  // the four states and the pictures
    std::array<dependency_node, followed> nodes{};

    storage() = default;
    storage(const storage&) = delete;
    storage& operator=(const storage&) = delete;
    ~storage() {
      for (dependency_node& node : nodes) watch_list::remove(node);
    }

    static void draw(lv_event_t* e) {
      const auto& node = descend<Path...>(Tree);
      const std::size_t cache = project<typename settings<storage>::tag>.hardware.data_cache.value;
      paint_band(e, [&](const pixel_band& band) {
        const collage_frame frame = framed(band, node.options, cache);
        for (const collage_slot& slot : node.pictures->slots())
          if (slot.shown) copy_piece(band, frame, slot.from, slot.at, slot.repeat);
      });
    }
  };

  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, build_state& st) {
    auto& s = storage_of<Tree, Path...>(st);
    const auto& node = descend<Path...>(Tree);
    dependency_node* free = s.nodes.data();
    s.follow_options(node.options, free);
    s.follow(graph_access::watchers(node.pictures->revision()), s.nodes.back());
    if (!s.paint_with(parent, &s.draw)) st.ok = false;
    return parent;
  }
};

template <std::size_t N>
inline constexpr bool is_structural<collage_node<N>> = true;

// ---- the pictures written as children ----------------------------------------------------------------

// A value of a picture: what it follows, or the constant it holds.
struct collage_value {
  const void* source;  // null for a constant
  source_ops_fn ops;
  std::int32_t constant;
  follow follows;
  bool set;

  std::int32_t number() const { return source != nullptr ? ops().number(source) : constant; }
};

// What a picture of a collage takes from its crui::image.
struct collage_image {
  collage_value src, x, y, hidden, inner_align;
  std::size_t refused;  // one more than the number of a member that a picture does not take, or 0
};

// The numbers in kept<W> of src, x, y, hidden and inner_align, W being "image".
template <fixed W>
consteval std::array<std::size_t, 5> collage_members_of() {
  constexpr std::string_view taken[]{"src", "x", "y", "hidden", "inner_align"};
  std::array<std::size_t, 5> at{};
  for (std::size_t i = 0; i < members_of_kept<W>.size(); ++i) {
    const std::string_view name = std::meta::identifier_of(members_of_kept<W>[i]);
    for (std::size_t p = 0; p < at.size(); ++p)
      if (name == taken[p]) at[p] = i;
  }
  return at;
}

template <fixed W>
inline constexpr auto collage_members = collage_members_of<W>();

// Member number P of those above, as a picture keeps it.
template <std::size_t P, class Node>
consteval collage_value collage_property(const Node& n) {
  const auto& a = n.p.[:members_of_kept<Node::kind>[collage_members<Node::kind>[P]]:];
  collage_value out{a.bound, a.bound_ops, 0, a.follows, a.set};
  // .src is a pointer: it is bound or it is a mistake.
  if constexpr (requires { static_cast<std::int32_t>(a.v.v0); }) {
    if (a.set && a.follows == follows_nothing) out.constant = static_cast<std::int32_t>(a.v.v0);
  }
  return out;
}

template <class Node>
consteval collage_image read_collage_image(const Node& n) {
  collage_image out{collage_property<0>(n), collage_property<1>(n), collage_property<2>(n), collage_property<3>(n),
                    collage_property<4>(n), 0};
  for (const std::size_t i : set_members_of(n))
    if (std::ranges::find(collage_members<Node::kind>, i) == collage_members<Node::kind>.end()) out.refused = i + 1;
  return out;
}

template <class T>
inline constexpr bool is_collage_image = false;
template <fixed W, class... Kids>
inline constexpr bool is_collage_image<node<W, Kids...>> = sizeof...(Kids) == 0 && W.sv() == "image";

// What crui::bind(picture) hands .src: S is the state of every crui::pixels.
template <class S>
consteval bool binds_pixels(source_ops_fn ops, bool small) {
  return std::meta::reflect_constant(ops) ==
         std::meta::reflect_constant(small ? source_ops_fn{&pixels_ops<S, true>} : source_ops_fn{&pixels_ops<S, false>});
}

template <class S>
consteval std::string_view collage_source_mistake(const collage_value& src) {
  const bool bound = src.follows == follows_state;
  if (bound && binds_pixels<S>(src.ops, true)) return "";
  if (bound && binds_pixels<S>(src.ops, false)) return collage_too_large;
  return "crui: a picture of a crui::collage takes its pixels from a crui::pixels: write "
         ".src = crui::bind(picture). The collage copies the pixels itself, so no other source will do.";
}

consteval std::string_view collage_place_mistake(const collage_value& at) {
  if (at.follows != follows_nothing && at.follows != follows_state)
    return "crui: the .x and .y of a picture of a crui::collage are a length or follow a state of one: "
           ".x = 12 * crui::px, or .x = crui::bind(marker_x).";
  if (at.follows == follows_nothing && !LV_COORD_IS_PX(at.constant))
    return "crui: the .x and .y of a picture of a crui::collage are pixels from the collage's point (0, 0), "
           "not a percentage or crui::size_content: write .x = 12 * crui::px.";
  return "";
}

consteval std::string_view collage_hidden_mistake(const collage_value& hidden) {
  if (hidden.follows == follows_nothing || hidden.follows == follows_state) return "";
  return "crui: the .hidden of a picture of a crui::collage is true, false or follows a state: "
         ".hidden = crui::bind(lost).";
}

consteval std::string_view collage_align_mistake(const collage_value& align) {
  if (!align.set || (align.follows == follows_nothing && align.constant == LV_IMAGE_ALIGN_TILE)) return "";
  return "crui: the .inner_align of a picture of a crui::collage is \"tile\", for a picture that goes on in "
         "every direction, or is left out: .x and .y place a picture.";
}

// The message for what is wrong with a picture, or an empty text. W is "image", S the state of a crui::pixels.
template <fixed W, class S>
consteval std::string_view collage_mistake(const collage_image& image) {
  if (image.refused != 0)
    return std::define_static_string(
      "crui: a picture of a crui::collage takes only .src, .x, .y, .hidden and .inner_align, and this one sets ." +
      str(std::meta::identifier_of(members_of_kept<W>[image.refused - 1])) +
      ". The collage draws it at its own size: size and turn all pictures with .scale and .turn of crui::collage, "
      "and put a widget beside the collage for anything else.");
  for (const std::string_view mistake :
       {collage_source_mistake<S>(image.src), collage_place_mistake(image.x), collage_place_mistake(image.y),
        collage_hidden_mistake(image.hidden), collage_align_mistake(image.inner_align)})
    if (!mistake.empty()) return mistake;
  return "";
}

// A picture as it is drawn: what of a collage_image the program keeps.
struct collage_piece {
  collage_value src, x, y, hidden;
  bool repeat;
};

// The number of states that the pictures follow. Told by `follows`: under a sanitizer GCC 16.2 does not compare
// every address with null in a constant expression.
template <std::size_t N>
consteval std::size_t collage_follows_in(const std::array<collage_image, N>& images) {
  std::size_t n = 0;
  for (const collage_image& i : images)
    for (const collage_value* value : {&i.src, &i.x, &i.y, &i.hidden}) n += value->follows == follows_state;
  return n;
}

template <class Pieces>
void copy_pieces(const pixel_band& band, const collage_frame& frame, const Pieces& pieces) {
  for (const collage_piece& piece : pieces) {
    if (piece.hidden.number() != 0) continue;
    // A crui::pixels always has its description: its state is set to nothing else.
    const auto& picture = *static_cast<const lv_image_dsc_t*>(piece.src.ops().read(piece.src.source).pointer);
    const source_pixels from{picture.data, picture.header.stride, static_cast<int>(picture.header.w),
                             static_cast<int>(picture.header.h)};
    copy_piece(band, frame, from, {piece.x.number(), piece.y.number()}, piece.repeat);
  }
}

template <class Pieces>
void follow_pieces(collage_widget& widget, const Pieces& pieces, dependency_node*& free) {
  for (const collage_piece& piece : pieces)
    for (const collage_value* value : {&piece.src, &piece.x, &piece.y, &piece.hidden})
      widget.follow(value->source, value->ops, free);
}

template <std::size_t N>
struct collage_images_node {
  collage_options options;
  std::array<collage_image, N> images;

  template <const auto& Tree, std::size_t... Path>
  struct storage : collage_widget {
    static constexpr std::size_t followed = 4 + collage_follows_in(descend<Path...>(Tree).images);
    std::array<dependency_node, followed> nodes{};

    // Copies, so that the program does not keep the tree.
    static constexpr collage_options options = descend<Path...>(Tree).options;
    static constexpr std::array<collage_piece, N> pieces = [] {
      std::array<collage_piece, N> out{};
      for (std::size_t i = 0; i < N; ++i) {
        const collage_image& image = descend<Path...>(Tree).images[i];
        out[i] = {image.src, image.x, image.y, image.hidden, image.inner_align.set};
      }
      return out;
    }();

    storage() = default;
    storage(const storage&) = delete;
    storage& operator=(const storage&) = delete;
    ~storage() {
      for (dependency_node& node : nodes) watch_list::remove(node);
    }

    static void draw(lv_event_t* e) {
      const std::size_t cache = project<typename settings<storage>::tag>.hardware.data_cache.value;
      paint_band(e, [&](const pixel_band& band) { copy_pieces(band, framed(band, options, cache), pieces); });
    }
  };

  template <const auto& Tree, std::size_t... Path>
  static lv_obj_t* build(lv_obj_t* parent, build_state& st) {
    // Named through Path: a state names crui::cfg, which a project may set after this header.
    using pixels_state = std::remove_cvref_t<
        decltype(std::declval<const pixels<sizeof...(Path) + 1, 1>&>().source())>;
    template for (constexpr auto i : indices<N>) {
      constexpr std::string_view mistake = collage_mistake<"image", pixels_state>(descend<Path...>(Tree).images[i]);
      static_assert(mistake.empty(), mistake);
    }
    auto& s = storage_of<Tree, Path...>(st);
    dependency_node* free = s.nodes.data();
    s.follow_options(s.options, free);
    follow_pieces(s, s.pieces, free);
    if (!s.paint_with(parent, &s.draw)) st.ok = false;
    return parent;
  }
};

template <std::size_t N>
inline constexpr bool is_structural<collage_images_node<N>> = true;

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

// The same with the pictures as its children, the first drawn first: see the top of this file.
template <class First, class... Rest>
constexpr auto collage(collage_options options, const First& first, const Rest&... rest) {
  constexpr bool pictures = detail::is_collage_image<First> && (detail::is_collage_image<Rest> && ...);
  static_assert(pictures,
                "crui: the children of a crui::collage are pictures, each a crui::image({...}) with no children of "
                "its own. Put other widgets beside the collage: crui::group({...}, crui::collage(...), "
                "crui::label({...})).");
  if constexpr (pictures)
    return detail::collage_images_node<1 + sizeof...(Rest)>{
        options, {detail::read_collage_image(first), detail::read_collage_image(rest)...}};
  else
    return detail::collage_images_node<0>{};
}

}  // namespace crui
