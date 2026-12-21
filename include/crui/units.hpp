#pragma once

// Unit types. LVGL takes a plain integer for pixels, percent, angles (in degrees or
// in tenths of a degree), times and opacity; these types keep them apart at compile
// time and cost nothing at run time.

#include <lvgl/lvgl.h>

#include <crui/detail/checked.hpp>

#include <compare>
#include <concepts>
#include <cstdint>
#include <utility>

namespace crui {

// A share of something: 50 * pct. Converts to a length or to an opacity.
struct percent {
  std::int32_t value = 0;
};

// A size or position: 120 * px, 50 * pct or crui::size_content.
class length {
  std::int32_t raw_ = 0;
  constexpr explicit length(std::int32_t raw) : raw_(raw) {}

 public:
  constexpr length() = default;
  constexpr length(percent p) : raw_(LV_PCT(p.value)) {}
  static constexpr length px(std::int32_t v) { return length{v}; }
  static constexpr length content() { return length{LV_SIZE_CONTENT}; }
  constexpr std::int32_t raw() const { return raw_; }
  friend constexpr bool operator==(length, length) = default;
};

// As large as the content needs.
inline constexpr length size_content = length::content();

namespace detail {

// Whether whole degrees can be written as tenths of a degree in an int32_t.
constexpr bool fits_tenths(std::int32_t degrees) {
  return degrees >= -214'748'364 && degrees <= 214'748'364;
}

// Degrees as tenths of a degree, rounded to the nearest one.
constexpr double nearest_tenth(double degrees) {
  return static_cast<double>(static_cast<std::int64_t>(degrees * 10 + (degrees < 0 ? -0.5 : 0.5)));
}

// Whether degrees with a fraction are a whole number of tenths that fits an int32_t.
// A double cannot hold most tenths exactly (22.3 is 22.300000000000000711), so a
// value within a thousandth of a tenth counts as that tenth.
constexpr bool whole_tenths(double degrees) {
  if (!(degrees >= -214'748'364.8 && degrees <= 214'748'364.7)) return false;  // also not a number
  const double off = degrees * 10 - nearest_tenth(degrees);
  return off > -0.001 && off < 0.001;
}

}  // namespace detail

struct decidegrees;

// An angle in whole degrees: 90 * deg. It is what most of LVGL takes (an arc, a scale).
// It converts to decidegrees, so 90 * deg can be written for every angle.
struct angle {
  std::int32_t degrees = 0;
  constexpr std::int32_t raw() const { return degrees; }
  constexpr operator decidegrees() const
    pre(detail::fits_tenths(degrees));
  friend constexpr bool operator==(angle, angle) = default;
};

// An angle in tenths of a degree: 22.5 * deg, or any whole angle such as 90 * deg.
// A few LVGL values have this resolution: the rotation of an image, and the
// transform rotation and skew of a style. Which ones is read from LVGL's doc
// comments: see crui/detail/angle_docs.hpp.
struct decidegrees {
  std::int32_t tenths = 0;
  constexpr std::int32_t raw() const { return tenths; }

  // Degrees as a number, as a design token or a document gives them: 22.5.
  static constexpr decidegrees from_number(double degrees)
    pre(detail::whole_tenths(degrees))
  {
    detail::keep_checked(detail::whole_tenths(degrees));
    return {static_cast<std::int32_t>(detail::nearest_tenth(degrees))};
  }

  operator angle() const = delete(
      "crui: this takes an angle in whole degrees, and the value may have a fraction of a degree "
      "(it is crui::decidegrees, as 22.5 * crui::deg is). Write whole degrees: 90 * crui::deg.");

  friend constexpr bool operator==(decidegrees, decidegrees) = default;
  // Without these, comparing the two kinds would be ambiguous.
  friend constexpr bool operator==(decidegrees a, angle b) {
    return a.tenths == std::int64_t{b.degrees} * 10;
  }
};

constexpr angle::operator decidegrees() const {
  detail::keep_checked(detail::fits_tenths(degrees));
  return {degrees * 10};
}

// How large something is drawn against its own size, in LVGL's count: 256 is the same size, so
// crui::scale{384} is one and a half times and crui::scale{128} a half.
struct scale {
  std::int32_t count = LV_SCALE_NONE;
  constexpr std::int32_t raw() const { return count; }
  friend constexpr bool operator==(scale, scale) = default;
};

// A time span in milliseconds: 300 * ms.
struct duration {
  std::uint32_t ms = 0;
  constexpr std::uint32_t raw() const { return ms; }
  friend constexpr bool operator==(duration, duration) = default;
};

// An opacity: 50 * pct, crui::opa::cover or crui::opa::transparent.
class opa {
  lv_opa_t raw_ = LV_OPA_COVER;
  constexpr explicit opa(lv_opa_t raw) : raw_(raw) {}

 public:
  constexpr opa() = default;
  constexpr opa(percent p)
      : raw_(static_cast<lv_opa_t>((p.value < 0 ? 0 : p.value > 100 ? 100 : p.value) * 255 / 100)) {}
  static constexpr opa from_raw(lv_opa_t raw) { return opa{raw}; }
  static const opa cover;
  static const opa transparent;
  constexpr lv_opa_t raw() const { return raw_; }
  friend constexpr bool operator==(opa, opa) = default;
};
inline constexpr opa opa::cover{};
inline constexpr opa opa::transparent{percent{0}};

// A horizontal or vertical length: a kind of length, as in mp-units. A plain length
// converts to either, so `.size = {320 * px, 240 * px}` just works; but a value that
// was named as one kind cannot be passed where the other is expected.
struct x_axis;
struct y_axis;

namespace detail {
template <class T>
concept axis = std::same_as<T, x_axis> || std::same_as<T, y_axis>;
}  // namespace detail

template <detail::axis Axis>
class along {
  length v_{};

 public:
  constexpr along() = default;

  template <class U>
    requires std::convertible_to<U, length>
  constexpr along(U&& u) : v_(static_cast<length>(std::forward<U>(u))) {}

  constexpr length get() const { return v_; }
  constexpr std::int32_t raw() const { return v_.raw(); }
  friend constexpr bool operator==(along, along) = default;
};

using horizontal = along<x_axis>;  // a width or an x position
using vertical = along<y_axis>;    // a height or a y position

namespace detail {

template <class T>
concept unit_count = std::integral<T> && !std::same_as<T, bool> && !std::same_as<T, char>;

// The count as an int32_t. A count that does not fit is a contract violation, and
// so a compile error in a constant expression.
template <unit_count T>
constexpr std::int32_t count(T n)
  pre(std::in_range<std::int32_t>(n))
{
  keep_checked(std::in_range<std::int32_t>(n));
  return static_cast<std::int32_t>(n);
}

}  // namespace detail

// Units, written as in mp-units: a number times a unit.
//   320 * px    50 * pct    90 * deg    22.5 * deg    300 * ms    2 * sec
inline namespace units {

inline constexpr struct px_unit {
} px;
inline constexpr struct pct_unit {
} pct;
inline constexpr struct deg_unit {
} deg;
inline constexpr struct ms_unit {
} ms;
inline constexpr struct sec_unit {
} sec;

template <detail::unit_count T>
constexpr length operator*(T n, px_unit) {
  return length::px(detail::count(n));
}
template <detail::unit_count T>
constexpr percent operator*(T n, pct_unit) {
  return {detail::count(n)};
}
template <detail::unit_count T>
constexpr angle operator*(T n, deg_unit) {
  return {detail::count(n)};
}
// Degrees with a fraction: 22.5 * deg. The number must be a whole number of tenths.
template <std::same_as<double> T>
constexpr decidegrees operator*(T n, deg_unit)
  pre(detail::whole_tenths(n))
{
  detail::keep_checked(detail::whole_tenths(n));
  return decidegrees::from_number(n);
}
template <detail::unit_count T>
constexpr duration operator*(T n, ms_unit)
  pre(n >= 0)
{
  detail::keep_checked(n >= 0);
  return {static_cast<std::uint32_t>(detail::count(n))};
}
template <detail::unit_count T>
constexpr duration operator*(T n, sec_unit)
  pre(n >= 0 && n <= 2'000'000)
{
  detail::keep_checked(n >= 0 && n <= 2'000'000);
  return {static_cast<std::uint32_t>(detail::count(n)) * 1000};
}

}  // namespace units

// A count of things: clicks, items, steps. The ready-made named value for the most
// common state that is not a measure.
//   constinit crui::state clicks{crui::counter{}};
//   clicks.update([](crui::counter c) { return ++c; });
struct counter {
  std::int32_t value = 0;

  constexpr counter& operator++() {
    ++value;
    return *this;
  }
  constexpr counter& operator--() {
    --value;
    return *this;
  }
  constexpr counter& operator+=(std::int32_t n) {
    value += n;
    return *this;
  }
  constexpr counter& operator-=(std::int32_t n) {
    value -= n;
    return *this;
  }
  friend constexpr auto operator<=>(const counter&, const counter&) = default;
};

// A color from 0xRRGGBB: crui::rgb(0x3366ff).
constexpr lv_color_t rgb(std::uint32_t hex)
  pre(hex <= 0xffffff)
{
  detail::keep_checked(hex <= 0xffffff);
  lv_color_t c{};
  c.red = static_cast<std::uint8_t>(hex >> 16);
  c.green = static_cast<std::uint8_t>(hex >> 8);
  c.blue = static_cast<std::uint8_t>(hex);
  return c;
}

}  // namespace crui
