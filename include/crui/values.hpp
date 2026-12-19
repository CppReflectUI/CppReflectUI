#pragma once

// The value types that property structs are made of: strict<T>, handler and arg<...>,
// and the rule that gives each LVGL setter parameter its C++ type.

#include <crui/config.hpp>
#include <crui/detail/angle_docs.hpp>
#include <crui/detail/api.hpp>
#include <crui/detail/enum_names.hpp>
#include <crui/detail/fixed_string.hpp>
#include <crui/detail/option_docs.hpp>
#include <crui/detail/settings.hpp>
#include <crui/detail/source.hpp>
#include <crui/event.hpp>
#include <crui/options.hpp>
#include <crui/units.hpp>

#include <algorithm>
#include <array>
#include <span>
#include <concepts>
#include <initializer_list>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace crui {

template <class T, class O>
class state;
template <class T>
class token;
template <class T>
struct raw_value;
template <class T>
class styled;

namespace detail {

// A literal compared with a string_view is written "..."sv: a view made from a pointer alone
// counts its characters in a loop that costs the compiler about 25,000 instructions each.
using namespace std::string_view_literals;

template <class T>
concept integer = std::integral<T> && !std::same_as<T, bool> && !std::same_as<T, char> &&
                  !std::same_as<T, wchar_t> && !std::same_as<T, char8_t> &&
                  !std::same_as<T, char16_t> && !std::same_as<T, char32_t>;

}  // namespace detail

// An integer or bool that only accepts its own kind, and only values that fit.
// So `.value = true` and `.value = 1.5` do not compile.
template <class T>
class strict {
  T v_{};

 public:
  constexpr strict() = default;

  template <detail::integer U>
    requires detail::integer<T>
  constexpr strict(U u)
    pre(std::in_range<T>(u))
      : v_(static_cast<T>(u)) {
    detail::keep_checked(std::in_range<T>(u));
  }

  template <std::same_as<bool> U>
    requires std::same_as<T, bool>
  constexpr strict(U u) : v_(u) {}

  constexpr T raw() const { return v_; }
};

namespace detail {

// A unit type whose plain value is a signed number: an angle, a length.
template <class U>
concept signed_unit = requires(const U& u) {
  { u.raw() } -> std::signed_integral;
};

}  // namespace detail

// A value of a unit type for a setter that takes it unsigned, such as the sweep of a
// spinner: lv_spinner_set_arc_sweep(obj, uint32_t angle). LVGL receives it unsigned,
// so a negative value is a contract violation, and a compile error for a constant.
template <detail::signed_unit U>
class nonnegative {
  U v_{};

 public:
  constexpr nonnegative() = default;

  constexpr nonnegative(U u)
    pre(u.raw() >= 0)
      : v_(u) {
    detail::keep_checked(u.raw() >= 0);
  }

  constexpr U get() const { return v_; }
  constexpr auto raw() const { return static_cast<std::make_unsigned_t<decltype(v_.raw())>>(v_.raw()); }
};

namespace detail {

// The failed expression is what the compiler prints for a part that takes a tree_handler,
// so its name says what to do.
template <class F>
inline constexpr bool without_captures__name_the_state_as_a_template_argument =
    std::convertible_to<F, void (*)()> || std::convertible_to<F, void (*)(event)>;

}  // namespace detail

// A handler that a constexpr tree can hold: a function, or a lambda that captures nothing.
// What a part that builds a constexpr tree takes for `.on_clicked`. A lambda with a capture
// is refused at the part's call: name the state as a template argument instead. For a handler
// that may capture one pointer, use crui::event_handler with view.on<>().
template <class F>
concept tree_handler = detail::without_captures__name_the_state_as_a_template_argument<F>;

// An event handler stored in a props struct: a function or a lambda without captures.
// For a handler with state, use view.on<LV_EVENT_...>() instead.
// No default member initializers: see crui::arg. An empty handler is `handler{}`.
// The way a finger moved in a swipe: the direction of the movement.
enum class swipe { left, right, up, down };

struct handler {
  void (*plain)();
  void (*with_event)(event);
  void (*with_swipe)(swipe);
  void (*with_turn)(counter);

  constexpr handler() = default;

  template <class F>
    requires std::convertible_to<F, void (*)()>
  constexpr handler(F f) : plain(f), with_event(nullptr), with_swipe(nullptr), with_turn(nullptr) {}

  template <class F>
    requires(!std::convertible_to<F, void (*)()>) && std::convertible_to<F, void (*)(event)>
  constexpr handler(F f) : plain(nullptr), with_event(f), with_swipe(nullptr), with_turn(nullptr) {}

  // For on_swiped: it gets the direction of the swipe.
  template <class F>
    requires(!std::convertible_to<F, void (*)()>) && (!std::convertible_to<F, void (*)(event)>) &&
            std::convertible_to<F, void (*)(swipe)>
  constexpr handler(F f) : plain(nullptr), with_event(nullptr), with_swipe(f), with_turn(nullptr) {}

  // For on_turned: it gets the steps of the turn, signed by its direction.
  template <class F>
    requires(!std::convertible_to<F, void (*)()>) && (!std::convertible_to<F, void (*)(event)>) &&
            (!std::convertible_to<F, void (*)(swipe)>) && std::convertible_to<F, void (*)(counter)>
  constexpr handler(F f) : plain(nullptr), with_event(nullptr), with_swipe(nullptr), with_turn(f) {}
};

namespace detail {

// How to write a value of type `t`, for the error message.
consteval bool is_made_from(std::meta::info t, std::meta::info a_template) {
  return std::meta::has_template_arguments(t) && std::meta::template_of(t) == a_template;
}

// How to write a value of one of the unit types, or an empty string for another type.
consteval std::string_view how_to_write_unit(std::meta::info t) {
  struct entry {
    std::meta::info type;
    std::string_view text;
  };
  for (const entry& e :
       {entry{^^length, "a length (120 * crui::px, 50 * crui::pct or crui::size_content)"},
        entry{std::meta::dealias(^^horizontal),
              "a width or x (120 * crui::px, 50 * crui::pct or crui::size_content, not a vertical "
              "length)"},
        entry{std::meta::dealias(^^vertical),
              "a height or y (120 * crui::px, 50 * crui::pct or crui::size_content, not a horizontal "
              "length)"},
        entry{^^angle, "an angle in whole degrees (90 * crui::deg)"},
        entry{^^decidegrees, "an angle (90 * crui::deg, or 22.5 * crui::deg with tenths of a degree)"},
        entry{^^duration, "a time (300 * crui::ms)"},
        entry{^^opa, "an opacity (50 * crui::pct)"},
        entry{std::meta::dealias(^^lv_color_t), "a color (crui::rgb(0x1b2430))"},
        entry{^^strict<bool>, "true or false"}})
    if (e.type == t) return e.text;
  return {};
}

// How to write a value that is no number with a unit: a list of options, a handler, a font, an LVGL value by name.
// Empty for another type.
consteval std::string how_to_write_kind(std::meta::info t) {
  if (t == ^^option_list)
    return "a list of options ({\"100%\", \"75%\", \"50%\"}, or crui::options_of<an enum>), or a text with a line "
           "break between the options";
  if (t == ^^handler)
    return "a function or a lambda that captures nothing: `&function`, `[] { ... }` or "
           "`[](crui::event e) { ... }`, or for on_swiped `[](crui::swipe d) { ... }`. A handler in a constexpr tree is a plain function pointer, "
           "so it cannot hold state: name the state as a template argument "
           "(`template <crui::dependency auto& Count>`) and use it in the lambda, or add the handler to "
           "the view with on<LV_EVENT_...>()";
  if (t == ^^styled<const lv_font_t*>)
    return "a font from a typography token (`type(tok.text.title)` with a crui::typeface, see "
           "crui/font.hpp), or crui::raw(font) for a font that no token names";
  if (std::meta::is_enum_type(t)) return "the name of an LVGL value in quotes, such as \"center\"";
  return {};
}

consteval std::string how_to_write(std::meta::info t) {
  if (const auto unit = how_to_write_unit(t); !unit.empty()) return str(unit);
  if (is_made_from(t, ^^strict)) return "a whole number (not bool, not floating point)";
  if (is_made_from(t, ^^nonnegative))
    return how_to_write(std::meta::template_arguments_of(t)[0]) + ", not negative";
  if (auto kind = how_to_write_kind(t); !kind.empty()) return kind;
  if (is_made_from(t, ^^styled))
    return "a design token (for example tok.space.md) or crui::raw(...), holding " +
           how_to_write(std::meta::template_arguments_of(t)[0]);
  return str(std::meta::display_string_of(t));
}

// What a value that was given is called in a message: CppReflectUI's words, not LVGL's or the compiler's.
consteval std::string given_name(std::meta::info t) {
  if (t == std::meta::dealias(^^lv_color_t)) return "a color";
  if (std::meta::is_array_type(t) && std::meta::remove_extent(t) == ^^char) return "a text";
  return str(std::meta::display_string_of(t));
}

// What the properties of a message take (ts) and what was given (us), as types.
using type_list = std::span<const std::meta::info>;

// "a width or x (...), then a color": what the property takes.
consteval std::string takes_text(type_list ts) {
  std::string m;
  for (std::size_t i = 0; i < ts.size(); ++i) m += (i ? ", then " : "") + how_to_write(ts[i]);
  return m;
}

// A style value that was given as the plain value inside the token or crui::raw that the property wants.
consteval bool is_bare_payload(std::meta::info wanted, std::meta::info given) {
  return is_made_from(wanted, ^^styled) && std::meta::template_arguments_of(wanted)[0] == given;
}

// The sentence after "You gave ...": what to write instead, when the mistake is one of two known ones.
consteval std::string wrong_value_hint(type_list ts, type_list us) {
  if (ts.size() == 1 && us.size() == 1) {
    if (is_bare_payload(ts[0], us[0])) return " A bare value is no token: write crui::raw(...) around it, or take it from the token file.";
    return {};
  }
  if (!us.empty() && ts.size() != us.size())
    return " The property takes " + decimal(ts.size()) + " values in braces, and this has " + decimal(us.size()) + ".";
  return {};
}

// The text of the message of a wrong value. A function of its own, so that the instance of
// wrong_value::message that every argument type needs holds a call and no more.
consteval std::string_view wrong_value_text(type_list ts, type_list us) {
  std::string m = "crui: wrong value for this property. It takes " + takes_text(ts) + ". You gave ";
  for (std::size_t i = 0; i < us.size(); ++i) m += (i ? ", " : "") + given_name(us[i]);
  m += us.empty() ? "nothing." : ".";
  return std::define_static_string(m + wrong_value_hint(ts, us));
}

consteval std::string_view bound_text(type_list ts, std::meta::info state) {
  return std::define_static_string("crui: this property takes " + takes_text(ts) + ", and the state holds " + given_name(state) +
                                   ". A state follows a property when its type, or the number inside its quantity or named type, is what the property takes.");
}

consteval std::string_view format_text(type_list ts) {
  return std::define_static_string("crui: crui::bind(state, format) is for text properties only, and this property takes " +
                                   takes_text(ts) + ". Bind the state without a format: crui::bind(state).");
}

template <class... Ts>
struct wrong_value {
  template <class... U>
  static consteval std::string_view message() {
    return wrong_value_text(std::array<std::meta::info, sizeof...(Ts)>{^^Ts...},
                            std::array<std::meta::info, sizeof...(U)>{std::meta::dealias(^^std::remove_cvref_t<U>)...});
  }

  // A state of type T that the property cannot follow.
  template <class T>
  static consteval std::string_view bound_message() {
    return bound_text(std::array<std::meta::info, sizeof...(Ts)>{^^Ts...}, std::meta::dealias(^^T));
  }

  // crui::bind(state, format) on a property that is not a text.
  static consteval std::string_view format_message() {
    return format_text(std::array<std::meta::info, sizeof...(Ts)>{^^Ts...});
  }
};

}  // namespace detail

namespace detail {

template <class T>
concept plain_state_value = integer<T> || std::same_as<T, bool> || std::is_enum_v<T>;

// Whether `t` is an integer, bool or enum type, and not a character type.
consteval bool is_plain_value_type(std::meta::info t) {
  // Parentheses: `^^char || x` would otherwise be parsed with the type.
  for (auto character : {(^^char), (^^wchar_t), (^^char8_t), (^^char16_t), (^^char32_t)})
    if (t == character) return false;
  return std::meta::is_integral_type(t) || std::meta::is_enum_type(t);
}

// The single data member of a class that wraps one plain value, or a null reflection.
template <class T>
consteval std::meta::info strong_member() {
  if (!std::meta::is_class_type(^^T)) return {};
  const auto members =
      std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::unchecked());
  if (members.size() != 1 || !std::meta::is_public(members[0])) return {};
  const auto t = std::meta::remove_cv(std::meta::dealias(std::meta::type_of(members[0])));
  return is_plain_value_type(t) ? members[0] : std::meta::info{};
}

// A quantity of a units library: a number with a unit, as mp_units::quantity is.
// The check is by shape, so this header does not include mp-units; a project that
// uses quantities includes it itself.
template <class T>
concept unit_quantity = requires(const T& q) {
  typename T::rep;
  T::unit;
  T::reference;
  { q.numerical_value_in(T::unit) } -> std::convertible_to<typename T::rep>;
  T{typename T::rep{}, T::reference};
  unit_symbol(T::unit);
};

// A quantity whose number is an integer: what an LVGL integer subject can carry.
template <class T>
concept integer_quantity = unit_quantity<T> && integer<typename T::rep>;

// A named value: a struct with exactly one public integer, bool or enum member,
// such as `struct tab_index { int value; };`. crui::angle and crui::duration are of this kind.
// A quantity is not one, even though mp-units happens to store it in one member.
template <class T>
concept strong_value = !unit_quantity<T> && strong_member<T>() != std::meta::info{};

// What a widget receives from a state of type T: T itself, or the member of a named value.
template <class T>
struct state_payload {
  using type = T;
};
template <strong_value T>
struct state_payload<T> {
  using type = typename[:std::meta::type_of(strong_member<T>()):];
};
template <integer_quantity T>
struct state_payload<T> {
  using type = typename T::rep;
};

// "%d km/h": how a quantity is shown by a text binding that has no format.
template <class Q>
inline constexpr const char* quantity_format = nullptr;
template <integer_quantity Q>
inline constexpr const char* quantity_format<Q> = [] {
  std::string f = "%d ";
  for (char c : unit_symbol(Q::unit)) {
    f.push_back(c);
    if (c == '%') f.push_back('%');
  }
  return std::define_static_string(f);
}();

}  // namespace detail

// A property bound to a state: crui::bind(speed). See crui/state.hpp.
template <class T>
struct binding {
  const void* source;
  detail::source_ops_fn ops;
};

// The format of a text binding: text with exactly one {} where the value goes,
// as in std::format. It is checked and turned into LVGL's printf form at compile time.
struct text_format {
  const char* printf;

  template <std::size_t N>
  consteval text_format(const char (&text)[N]) : printf(nullptr) {
    std::string out;
    int places = 0;
    for (std::size_t i = 0; i + 1 < N; ++i) {
      if (text[i] == '{' && text[i + 1] == '}') {
        out += "%d";
        ++places;
        ++i;
      } else if (text[i] == '%') {
        out += "%%";
      } else {
        out.push_back(text[i]);
      }
    }
    if (places != 1)
      detail::fail("crui: a text binding format needs exactly one {} for the value, "
                                 "for example \"{} km/h\".");
    printf = std::define_static_string(out);
  }
};

// A font property bound to a font that is drawn on the device: crui::bind(title).
// See crui/scaled_font.hpp.
struct font_binding {
  const void* source;  // the crui::scaled_font, or what a sized font of crui/font.hpp reads
  detail::source_ops_fn ops{};  // of a sized font; a crui::scaled_font has none
  // Says which of the two it is: under a sanitizer GCC 16.2 does not compare a function's address
  // with null in a constant expression.
  bool sized{};
};

// A text property bound to a state through a format: crui::bind(speed, "{} km/h").
template <class T>
struct formatted_binding {
  const void* source;
  detail::source_ops_fn ops;
  const char* format;
};

namespace detail {

template <class T>
inline constexpr bool is_binding = false;
template <class T>
inline constexpr bool is_binding<binding<T>> = true;
template <class T>
inline constexpr bool is_binding<formatted_binding<T>> = true;
template <>
inline constexpr bool is_binding<font_binding> = true;

// Whether a pointer constant is null. Compared by reflection: under a sanitizer GCC 16.2
// does not compare the address of a function or of a static object with null in a
// constant expression.
template <class P>
consteval bool is_null(P p) {
  return std::meta::reflect_constant(p) == std::meta::reflect_constant(P{});
}

// Whether T is a whole number of a property, strict<I>.
template <class T>
inline constexpr bool is_strict = false;
template <class I>
inline constexpr bool is_strict<strict<I>> = true;

// What a binding to a state of the enum T tells the property: the name of the enum, or null
// for any other type. A dropdown or a roller whose options are made from an enum follows
// such a state (see crui/options.hpp); the tag lets the compiler check that the state and
// the options are of the same enum.
template <class T>
inline constexpr const char* enum_tag = [] -> const char* {
  if constexpr (std::is_enum_v<T>)
    return std::define_static_string(type_text<T>());
  else
    return nullptr;
}();

// What a property of a node follows: nothing, a state, a field of a row of crui::each, or the
// choice of options with a state of an enum (see crui/options.hpp).
// A number, because under a sanitizer GCC cannot tell at compile time that an address is
// not null, nor that two functions differ.
enum follow : unsigned char { follows_nothing, follows_state, follows_row_field, follows_choice, follows_font_size };

// What a binding to a state of type T makes of a property whose first value is First: a state
// of an enum that a whole number follows is the choice of options. A tag in the type, so that
// the tree tells it with one comparison and not with a template for each property.
// A type of ours that says its unit: its number means nothing as another unit's.
template <class T>
concept unit_value = std::same_as<T, length> || std::same_as<T, percent> || std::same_as<T, angle> ||
                     std::same_as<T, decidegrees> || std::same_as<T, duration>;

// Whether a state of type T can be what a style value follows: `.transform_scale =
// crui::bind(zoom)` in a widget's own style. A watcher makes the style value from the state's
// number alone, so the state holds exactly what the style value holds (a length, tenths of a
// degree, a colour), a percentage for an opacity, or a number with no unit of ours for a whole
// number. A font follows a crui::scaled_font, and nothing that is a pointer follows a state.
template <class T, class First>
inline constexpr bool follows_style_value = false;
template <class T>
inline constexpr bool is_styled = false;
template <class X>
inline constexpr bool is_styled<styled<X>> = true;
template <class T, class X>
  requires(!std::is_pointer_v<X>)
inline constexpr bool follows_style_value<T, styled<X>> =
    std::same_as<T, X> || (std::same_as<X, opa> && std::same_as<T, percent>) ||
    (is_strict<X> && !unit_value<T> && std::convertible_to<typename state_payload<T>::type, X>);

template <class T, class First>
inline constexpr follow follows_of_binding = std::is_enum_v<T> && is_strict<First> ? follows_choice : follows_state;

// A property bound to a field of a row: crui::bind(&track::title), see crui/list.hpp. It holds
// what a state's binding holds, and tells crui::arg that it follows a row.
template <class T>
struct row_binding {
  const void* source;
  detail::source_ops_fn ops;
};
template <class T>
struct row_formatted_binding {
  const void* source;
  detail::source_ops_fn ops;
  const char* format;
};
template <class T>
inline constexpr bool is_binding<row_binding<T>> = true;
template <class T>
inline constexpr bool is_binding<row_formatted_binding<T>> = true;

// What a binding to a field of a row (crui::bind(&track::title), see crui/list.hpp) holds
// where a state's binding has the function that finds its table (source_ops). crui::each applies such
// a property with each row's value. A tree outside crui::each refuses it at compile time;
// view.set() at run time reaches this function, which breaks its contract.
inline const source_ops& row_field_marker() {
  contract_assert(false &&
                  "crui::bind(&T::field) follows a field of a row: use it in the row template of crui::each");
  static constexpr source_ops none{};
  return none;
}

}  // namespace detail

namespace detail {

// Unit types and strict<> hand LVGL their plain value; everything else passes as is.
template <class T>
constexpr decltype(auto) lower(const T& x) {
  if constexpr (requires { x.raw(); })
    return x.raw();
  else
    return (x);
}

// A text that is not ended by a zero, as plain members: what a std::string_view is
// lowered to. std::string_view itself has a constructor to run, even when it is empty.
struct text_span {
  const char* data;
  std::size_t size;
  constexpr operator std::string_view() const { return {data, size}; }
};

constexpr text_span lower(std::string_view text) { return {text.data(), text.size()}; }

// What LVGL receives for a value of type T: the plain value of a unit type, of
// strict<> or of a style value; T itself for anything else.
template <class T>
using lowered = std::remove_cvref_t<decltype(lower(std::declval<const T&>()))>;

// Members of the given types, called <prefix>0, <prefix>1, ...: what
// std::meta::define_aggregate needs to make a struct of them.
consteval std::vector<std::meta::info> numbered_members(
    char prefix, std::initializer_list<std::meta::info> types) {
  std::vector<std::meta::info> specs;
  for (auto type : types)
    specs.push_back(std::meta::data_member_spec(type, {.name = prefix + decimal(specs.size())}));
  return specs;
}

template <class... Ts>
struct values_of {
  struct type;
  consteval { std::meta::define_aggregate(^^type, numbered_members('v', {^^Ts...})); }
};

// The values of one property, as LVGL takes them: a struct with the members v0, v1, ...
// Reflection makes it, so it has no constructor and no default member initializer.
// That matters to the compiler: see crui::arg.
template <class... Ts>
using values = typename values_of<lowered<Ts>...>::type;

// True for a values struct of one member, which most properties have: its value is then named,
// `v.v0`, and the code that expands a values struct is not instantiated for it.
template <class V>
concept one_value = requires(const V& v) { v.v0; } && !requires(const V& v) { v.v1; };

// The members of a values struct, in order.
template <class V>
inline constexpr auto value_members =
    std::define_static_array(std::meta::nonstatic_data_members_of(^^V, std::meta::access_context::unchecked()));

// Member K of the values struct v.
template <std::size_t K, class V>
[[gnu::always_inline]] constexpr const auto& value_at(const V& v) {
  constexpr auto m = value_members<V>[K];
  return v.[:m:];
}

// Calls f with every member of the values struct v: what `const auto& [... x] = v` does, without
// a structured binding pack, which GCC 16 cannot stream with -flto (GCC PR 123970).
template <class V, class F>
[[gnu::always_inline]] constexpr decltype(auto) with_values(const V& v, F&& f) {
  return [&]<std::size_t... K> [[gnu::always_inline]] (std::index_sequence<K...>) -> decltype(auto) {
    return std::forward<F>(f)(value_at<K>(v)...);
  }(std::make_index_sequence<value_members<V>.size()>{});
}

}  // namespace detail

namespace detail {

// A text in quotes given for a parameter that takes the enum T: the name of an enumerator.
template <class U, class T>
concept quoted_name_for = std::is_enum_v<T> && std::is_array_v<std::remove_cvref_t<U>> &&
                          std::same_as<std::remove_extent_t<std::remove_cvref_t<U>>, char>;

// Whether one of the values Us, given for the parameters Ts, is such a name.
template <class Ts, class Us>
inline constexpr bool names_an_enumerator = false;
template <class... Ts, class... Us>
  requires(sizeof...(Ts) == sizeof...(Us))
inline constexpr bool names_an_enumerator<std::tuple<Ts...>, std::tuple<Us...>> =
    (quoted_name_for<Us, Ts> || ...);

// One value for a parameter that takes the enum E: an enumerator, or its name in quotes.
// The name is read where it is written, so the values beside it may be made at run time.
template <class E>
struct enumerator_or_name {
  E value;

  constexpr enumerator_or_name(E e) : value(e) {}

  template <std::size_t N>
  consteval enumerator_or_name(const char (&name)[N]) : value(enumerator_named<E>(name)) {}
};

// What a property takes for a parameter of type T, where a name may stand for an enumerator.
template <class T>
using value_or_name = std::conditional_t<std::is_enum_v<T>, enumerator_or_name<T>, T>;

template <class T>
constexpr const T& given_value(const T& v) {
  return v;
}

template <class E>
constexpr E given_value(const enumerator_or_name<E>& v) {
  return v.value;
}

}  // namespace detail

namespace detail {

// A subject carries a plain number, and a property in tenths of a degree would read the whole
// degrees of a state of crui::angle as tenths.
template <class T, class First>
inline constexpr bool degrees_for_tenths =
    std::same_as<T, angle> && (std::same_as<First, decidegrees> || std::same_as<First, styled<decidegrees>>);

// Whether a state of T follows a property that is no style value. A state of an enum follows the
// whole number of a property too: the choice of a dropdown or a roller whose options come from
// crui::options_of (checked where it is used). `Text` says that the property shows T as a text.
template <class T, class First, bool Text>
inline constexpr bool follows_plain_value =
    Text || std::convertible_to<T, First> || std::convertible_to<typename state_payload<T>::type, First> ||
    (std::is_enum_v<T> && is_strict<First>);

// Whether a state of T follows a property whose first value is First: for a style value only
// follows_style_value decides.
template <class T, class First, bool Text>
inline constexpr bool binds_to = is_styled<First> ? follows_style_value<T, First> : follows_plain_value<T, First, Text>;

}  // namespace detail

// One member of a props struct: unset, the arguments of one setter, or a binding.
//
// It has no default member initializers and holds plain values, on purpose. An
// `arg{}` is then all zeros and the compiler writes it down without a call. A props
// struct has thousands of unset members; with a constructor to run for each one, a
// tree of a hundred widgets took minutes to compile. So an unset arg must be made
// with braces: `arg a{};`, never `arg a;`.
template <class... Ts>
struct arg {
  bool set;
  detail::follow follows;  // what the property follows; `bound` is set unless nothing
  detail::values<Ts...> v;  // v.v0, v.v1, ...: what LVGL takes

  // Set when the property follows a state instead of holding a value.
  const void* bound;
  detail::source_ops_fn bound_ops;
  const char* bound_format;

  // The types of the property, as they are written: arg<angle>::types is std::tuple<angle>.
  using types = std::tuple<Ts...>;

  constexpr arg() = default;

  // Accepts anything, so that a wrong value gets the message below instead of
  // the compiler's "could not convert".
  template <class... U>
    requires(sizeof...(U) > 0) &&
            (!(sizeof...(U) == 1 && ((std::same_as<std::remove_cvref_t<U>, arg> ||
                                      detail::is_binding<std::remove_cvref_t<U>>) && ...))) &&
            (!detail::names_an_enumerator<types, std::tuple<U...>>)
  constexpr arg(U&&... u)
      : set(true), follows(detail::follows_nothing), v(convert(std::forward<U>(u)...)), bound(nullptr), bound_ops(nullptr),
        bound_format(nullptr) {}

  // An LVGL enumerator by its name: `.align = "center"`, `.flex_align = {"start", "center", "center"}`.
  // The name is the enumerator without what all of them share, in lower case.
  template <std::size_t... N>
    requires(sizeof...(N) == sizeof...(Ts)) && (std::is_enum_v<Ts> && ...)
  consteval arg(const char (&... name)[N])
      : set(true), follows(detail::follows_nothing), v(convert(detail::enumerator_named<Ts>(name)...)), bound(nullptr),
        bound_ops(nullptr), bound_format(nullptr) {}

  // A list of options: `.options = {"100%", "75%", "50%"}`, joined by the compiler.
  template <std::size_t... N>
    requires(sizeof...(N) >= 2) && std::same_as<types, std::tuple<option_list>>
  consteval arg(const char (&... item)[N]) : arg(option_list{item...}) {}

  // A name beside values of other kinds: `.options = {"Mon\nTue", "infinite"}` for a
  // setter that takes a text, then an enumerator.
  constexpr arg(detail::value_or_name<Ts>... u)
    requires(sizeof...(Ts) > 1) && (std::is_enum_v<Ts> || ...)
      : set(true), follows(detail::follows_nothing), v(convert(detail::given_value(u)...)), bound(nullptr), bound_ops(nullptr),
        bound_format(nullptr) {}

  template <class T>
  constexpr arg(binding<T> b)
      : set(true), follows(detail::follows_of_binding<T, std::tuple_element_t<0, types>>), v{}, bound(b.source),
        bound_ops(b.ops), bound_format(text_of_quantity<T> ? detail::quantity_format<T> : detail::enum_tag<T>) {
    using first = std::tuple_element_t<0, types>;
    static_assert(!detail::degrees_for_tenths<T, first>,
                  "crui: this property is in tenths of a degree, and a state of crui::angle holds "
                  "whole degrees. Give the state the type of the property: "
                  "`crui::state<crui::decidegrees> turn{90 * crui::deg};`.");
    static_assert(detail::degrees_for_tenths<T, first> || detail::binds_to<T, first, text_of_quantity<T>>,
                  detail::wrong_value<Ts...>::template bound_message<T>());
  }

  // A field of a row of crui::each: checked as a state's binding, and marked.
  template <class T>
  constexpr arg(detail::row_binding<T> b) : arg(binding<T>{b.source, b.ops}) {
    static_assert(detail::follows_of_binding<T, std::tuple_element_t<0, types>> != detail::follows_choice,
                  "crui: a field of a row that holds an enum cannot follow a whole number. The choice of "
                  "options follows a state of the enum: .selected = crui::bind(state).");
    follows = detail::follows_row_field;
  }

  template <class T>
  constexpr arg(detail::row_formatted_binding<T> b) : arg(formatted_binding<T>{b.source, b.ops, b.format}) {
    follows = detail::follows_row_field;
  }

  constexpr arg(font_binding b) : set(true), follows(b.sized ? detail::follows_font_size : detail::follows_state), v{}, bound(b.source), bound_ops(b.ops), bound_format(nullptr) {
    static_assert(sizeof...(Ts) == 1 && (std::same_as<Ts, styled<const lv_font_t*>> && ...),
                  "crui: crui::bind(font) is for a font property of a style, such as .text_font.");
  }

  template <class T>
  constexpr arg(formatted_binding<T> b)
      : set(true), follows(detail::follows_state), v{}, bound(b.source), bound_ops(b.ops), bound_format(b.format) {
    static_assert(sizeof...(Ts) == 1 && (std::same_as<Ts, const char*> && ...),
                  detail::wrong_value<Ts...>::format_message());
  }

 private:
  // A quantity bound to a text property is shown with its unit: "120 km/h".
  template <class T>
  static constexpr bool text_of_quantity = detail::integer_quantity<T> && sizeof...(Ts) == 1 &&
                                           (std::same_as<Ts, const char*> && ...);

  template <class... U>
  static constexpr bool fits = sizeof...(U) == sizeof...(Ts) && requires {
    requires(std::convertible_to<U, Ts> && ...);
  };

  template <class... U>
  static constexpr detail::values<Ts...> convert(U&&... u) {
    static_assert(fits<U...>, detail::wrong_value<Ts...>::template message<U...>());
    if constexpr (fits<U...>)
      return {detail::lower(static_cast<Ts>(std::forward<U>(u)))...};
    else
      return {};  // unreachable: keeps the message above the only error
  }
};

namespace detail {

// The last member of every props struct and of every style. It has no default
// constructor, so that `crui::props<"arc"> p;` does not compile: without braces the
// members of p would hold whatever was in memory, and each one says whether it is
// set. `crui::props<"arc"> p{};` makes this member from the empty braces.
struct made_with_braces {
  constexpr made_with_braces(std::initializer_list<int>) {}
};

// The member that carries it, for std::meta::define_aggregate.
consteval std::meta::info braces_member() {
  return std::meta::data_member_spec(^^made_with_braces,
                                     {.name = "made_with_braces", .no_unique_address = true});
}

// The members of a struct that ends with made_with_braces, without that one.
consteval std::vector<std::meta::info> members_before_braces(std::meta::info type) {
  auto members =
      std::meta::nonstatic_data_members_of(type, std::meta::access_context::unchecked());
  members.pop_back();
  return members;
}

consteval bool has(std::string_view s, std::string_view part) {
  return s.find(part) != std::string_view::npos;
}

consteval bool is_one_of(std::string_view s, std::initializer_list<std::string_view> names) {
  for (auto n : names)
    if (s == n) return true;
  return false;
}

// Merges the sorted runs from[lo, mid) and from[mid, hi) of indices into items into to[lo, hi),
// by name. On equal names the first run goes first, so the sort is stable.
template <class Item>
consteval void merge_by_name(const std::vector<Item>& items, const std::vector<std::size_t>& from,
                             std::vector<std::size_t>& to, std::size_t lo, std::size_t mid, std::size_t hi) {
  std::size_t i = lo, j = mid, k = lo;
  while (i < mid && j < hi) to[k++] = items[from[j]].name < items[from[i]].name ? from[j++] : from[i++];
  while (i < mid) to[k++] = from[i++];
  while (j < hi) to[k++] = from[j++];
}

// Sorts items that have a `name` by it, stably. A merge sort of indices: the compiler's cost
// is the comparisons of names, which an insertion sort does n * n / 4 times. std::sort and
// std::stable_sort do not compile for an item that holds a std::meta::info.
template <class Item>
consteval void sort_by_name(std::vector<Item>& items) {
  const std::size_t n = items.size();
  std::vector<std::size_t> order(n), merged(n);
  for (std::size_t i = 0; i < n; ++i) order[i] = i;
  for (std::size_t width = 1; width < n; width *= 2) {
    for (std::size_t lo = 0; lo < n; lo += 2 * width)
      merge_by_name(items, order, merged, lo, std::min(lo + width, n), std::min(lo + 2 * width, n));
    order.swap(merged);
  }
  std::vector<Item> sorted;
  sorted.reserve(n);
  for (const std::size_t i : order) sorted.push_back(std::move(items[i]));
  items = std::move(sorted);
}

// Merges the sorted runs of indices into items, by group and then by name. As merge_by_name, with
// the group an integer that the item carries.
template <class Item>
consteval void merge_by_group(const std::vector<Item>& items, const std::vector<std::size_t>& from,
                              std::vector<std::size_t>& to, std::size_t lo, std::size_t mid, std::size_t hi) {
  std::size_t i = lo, j = mid, k = lo;
  while (i < mid && j < hi) {
    const Item& a = items[from[i]];
    const Item& b = items[from[j]];
    to[k++] = b.group < a.group || (b.group == a.group && b.name < a.name) ? from[j++] : from[i++];
  }
  while (i < mid) to[k++] = from[i++];
  while (j < hi) to[k++] = from[j++];
}

// Sorts items that have a `group` and a `name` by group and then by name, stably: sort_by_name
// with the group in front.
template <class Item>
consteval void sort_by_group_and_name(std::vector<Item>& items) {
  const std::size_t n = items.size();
  std::vector<std::size_t> order(n), merged(n);
  for (std::size_t i = 0; i < n; ++i) order[i] = i;
  for (std::size_t width = 1; width < n; width *= 2) {
    for (std::size_t lo = 0; lo < n; lo += 2 * width)
      merge_by_group(items, order, merged, lo, std::min(lo + width, n), std::min(lo + 2 * width, n));
    order.swap(merged);
  }
  std::vector<Item> sorted;
  sorted.reserve(n);
  for (const std::size_t i : order) sorted.push_back(std::move(items[i]));
  items = std::move(sorted);
}

// Names that cannot be used for a generated struct member.
consteval bool is_keyword(std::string_view s) {
  return is_one_of(s, {"auto"sv,     "bool"sv,   "break"sv,  "case"sv,     "char"sv,      "class"sv,  "const"sv,
                       "continue"sv, "default"sv, "delete"sv, "do"sv,       "double"sv,    "else"sv,   "enum"sv,
                       "export"sv,   "false"sv,  "float"sv,  "for"sv,      "if"sv,        "inline"sv, "int"sv,
                       "long"sv,     "namespace"sv, "new"sv, "operator"sv, "private"sv,   "public"sv, "return"sv,
                       "short"sv,    "signed"sv, "static"sv, "struct"sv,   "switch"sv,    "template"sv, "this"sv,
                       "true"sv,     "union"sv,  "unsigned"sv, "using"sv,  "virtual"sv,   "void"sv,   "while"sv});
}

// Whether the property or its parameter is named after one of these words.
consteval bool named_after(std::string_view prop, std::string_view parameter,
                           std::initializer_list<std::string_view> words) {
  for (auto w : words)
    if (has(prop, w) || has(parameter, w)) return true;
  return false;
}

// Whether the property or its parameter is named as LVGL names an angle.
consteval bool is_angle_name(std::string_view prop, std::string_view parameter) {
  return named_after(prop, parameter, {"angle"sv, "rotation"sv, "skew"sv});
}

// The unit type of a numeric setter parameter, judged by the names LVGL uses, or
// a null reflection if they say nothing. An angle may still be decidegrees: see
// value_type.
consteval std::meta::info unit_of(std::string_view prop, std::string_view parameter) {
  if (named_after(prop, parameter, {"opa"sv})) return ^^opa;
  if (is_angle_name(prop, parameter)) return ^^angle;
  if (named_after(prop, parameter, {"duration"sv, "time"sv, "delay"sv, "period"sv})) return ^^duration;
  if (is_one_of(parameter, {"x"sv, "w"sv, "width"sv})) return ^^horizontal;
  if (is_one_of(parameter, {"y"sv, "h"sv, "height"sv})) return ^^vertical;
  return {};
}

// The name of a parameter, or an empty name when it has none.
consteval std::string_view parameter_name(std::meta::info param) {
  return std::meta::has_identifier(param) ? std::meta::identifier_of(param) : std::string_view{};
}

// The unit type for a parameter of the C type `t`. A unit whose plain value is signed
// becomes nonnegative<unit> for an unsigned parameter, which LVGL then receives unsigned.
consteval std::meta::info unit_for_parameter(std::meta::info unit, std::meta::info t) {
  if (!std::meta::is_unsigned_type(t)) return unit;  // most are signed: no lookup then
  const auto plain = std::meta::dealias(std::meta::substitute(^^lowered, {unit}));
  return std::meta::is_signed_type(plain) ? std::meta::substitute(^^nonnegative, {unit}) : unit;
}

// The C++ type that the parameter `param` of `setter` gets in the props struct.
// The unit is inferred from the names LVGL uses, because C only says int32_t. Whether
// an angle is in degrees or in tenths of a degree is not in the names either: that is
// read from the setter's doc comment (see crui/detail/angle_docs.hpp).
// Style values follow other rules: see style_value_type in style.hpp.
// D only delays reading the doc comments until a setter with an angle is met.
template <class D = void>
consteval std::meta::info value_type(std::meta::info setter, std::string_view prop,
                                     std::meta::info param) {
  const auto raw = std::meta::type_of(param);
  const auto t = std::meta::remove_cv(std::meta::dealias(raw));
  const std::string_view name =
      std::meta::has_identifier(param) ? std::meta::identifier_of(param) : std::string_view{};

  if (std::meta::is_arithmetic_type(t) && t != ^^bool)
    if (const auto unit = unit_of(prop, name); unit != std::meta::info{})
      return unit_for_parameter(unit == ^^angle ? angle_type_of<D>(setter) : unit, t);
  if (std::meta::is_integral_type(t)) return std::meta::substitute(^^strict, {t});
  return raw;
}


template <std::size_t N>
inline constexpr auto indices = [] {
  std::array<std::size_t, N> a{};
  for (std::size_t i = 0; i < N; ++i) a[i] = i;
  return a;
}();


template <class... Ts>
constexpr bool is_set(const arg<Ts...>& a) {
  return a.set;
}

}  // namespace detail

// ---- design tokens and styles ----------------------------------------------

namespace detail {
struct from_design_tokens {};
}  // namespace detail

// A value that was read from a design token file. It converts to the plain value.
template <class T>
class token {
  T v_{};

 public:
  constexpr token() = default;
  constexpr token(T v, detail::from_design_tokens) : v_(v) {}
  constexpr operator const T&() const { return v_; }
  constexpr const T& operator*() const { return v_; }
  constexpr const T* operator->() const { return &v_; }
};

// A style value that is deliberately not a design token. See crui::raw.
template <class T>
struct raw_value {
  T value;
};

// Marks a style value as a deliberate exception to "styles use design tokens":
// crui::raw(1 * crui::px). Easy to search for in a review.
template <class T>
constexpr raw_value<T> raw(T value) {
  return {value};
}

namespace detail {

template <class T>
inline constexpr bool is_token_or_raw = false;
template <class T>
inline constexpr bool is_token_or_raw<token<T>> = true;
template <class T>
inline constexpr bool is_token_or_raw<raw_value<T>> = true;

}  // namespace detail

// The type of a design value in a style: a color, length, opacity, time or number.
// It only accepts a design token or crui::raw(...), so that styles cannot drift away
// from the design system. Set rules.raw_style_values in the settings to accept plain values.
namespace detail {

// A number token as a whole number. A fraction is a contract violation, and so a
// compile error for a token. This is a function of its own because GCC 16.2 cannot
// evaluate a contract_assert in a constructor whose argument is a temporary.
template <integer R>
constexpr R whole_number(double v)
  pre(static_cast<double>(static_cast<R>(v)) == v)
{
  keep_checked(static_cast<double>(static_cast<R>(v)) == v);
  return static_cast<R>(v);
}

// A value that a number token can be: the type says how with T::from_number(double).
template <class T>
concept made_from_number = requires(double number) {
  { T::from_number(number) } -> std::same_as<T>;
};

}  // namespace detail

template <class T>
class styled {
  T v_{};

 public:
  constexpr styled() = default;

  template <class U>
    requires std::convertible_to<const U&, T>
  constexpr styled(const token<U>& t) : v_(static_cast<T>(*t)) {}

  // A number token from 0 to 1 is an opacity.
  constexpr styled(const token<double>& t)
    requires std::same_as<T, opa>
      : v_(percent{static_cast<std::int32_t>(*t * 100 + 0.5)}) {}

  // A number token that is a whole number.
  template <std::same_as<double> N>
    requires requires { typename std::type_identity_t<decltype(T{}.raw())>; } &&
             detail::integer<decltype(T{}.raw())> && (!std::convertible_to<const N&, T>) &&
             (!detail::made_from_number<T>)
  constexpr styled(const token<N>& t) : v_(detail::whole_number<decltype(T{}.raw())>(*t)) {}

  // A number token for a value that says how it is made from a number: an angle
  // with tenths of a degree is a number of degrees, such as 22.5.
  constexpr styled(const token<double>& t)
    requires detail::made_from_number<T>
      : v_(T::from_number(*t)) {}

  template <class U>
    requires std::convertible_to<const U&, T>
  constexpr styled(const raw_value<U>& r) : v_(static_cast<T>(r.value)) {}

  // A plain value, when the project allows it: see rules.raw_style_values in crui/config.hpp.
  // O only delays reading the setting until this constructor is considered.
  template <class U, class O = override>
    requires(detail::project<O>.rules.raw_style_values) && (!detail::is_token_or_raw<std::remove_cvref_t<U>>) &&
            (!std::same_as<std::remove_cvref_t<U>, styled>) && std::convertible_to<U, T>
  constexpr styled(U&& u) : v_(static_cast<T>(std::forward<U>(u))) {}

  constexpr decltype(auto) raw() const { return detail::lower(v_); }
};

namespace detail {

template <class T>
inline constexpr bool is_design_token = false;
template <class T>
inline constexpr bool is_design_token<token<T>> = true;

template <class X, class T>
inline constexpr bool is_token_holding = false;
template <class T>
inline constexpr bool is_token_holding<token<T>, T> = true;

}  // namespace detail

// A design token of any kind: tok.color.surface, tok.space.md. Where a part takes a value
// that it hands to a style, and wants the design system's value rather than a number.
template <class X>
concept token_value = detail::is_design_token<std::remove_cvref_t<X>>;

// A design token that holds a T: crui::token_of<decltype(tok.color.surface), lv_color_t>.
// A group of tokens (a colour pair, say) is a struct of tokens, and is not a token itself.
template <class X, class T>
concept token_of = detail::is_token_holding<std::remove_cvref_t<X>, T>;

// A font that a style takes for `.text_font`: a typography token made into a font by
// crui::typeface, crui::raw(font) for a font that no token names, or crui::bind(scaled) for a
// font that is drawn on the device. See crui/font.hpp and crui/scaled_font.hpp.
template <class F>
concept font_value = std::convertible_to<F, styled<const lv_font_t*>> ||
                 std::same_as<std::remove_cvref_t<F>, font_binding>;

}  // namespace crui
