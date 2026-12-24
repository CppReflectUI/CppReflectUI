#pragma once

// What the touch chip's report says (CST9217, register 0xD000): up to two points. The vendor's driver keeps
// one; the port reads the report itself and the touch panel pairs the points with fingers.
//
// The layout, as measured on the board (docs/research/watch-live-data.md, "Two fingers on the board's touch
// chip"): five bytes of the first point, the count in byte 5 (the high bit is not part of it), the
// acknowledge in byte 6, the second point from byte 7 in the layout of the first. A point is: its status in
// the low nibble of byte 0 (6 is a touch), the high eight bits of x and y in bytes 1 and 2, and the low four
// bits of both in byte 3 (x high nibble, y low nibble).

#include <crui/display.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace board {

inline constexpr std::size_t report_points      = 2;
inline constexpr std::size_t report_bytes       = 15;
inline constexpr std::uint8_t report_ack        = 0xAB;
inline constexpr std::uint8_t report_status     = 0x06;
inline constexpr std::size_t point_bytes        = 5;
inline constexpr std::size_t second_point_extra = 2;  // the count and the acknowledge lie between the points
inline constexpr std::size_t count_at           = 5;
inline constexpr std::size_t ack_at             = 6;
inline constexpr std::uint8_t count_mask        = 0x7F;
inline constexpr std::uint8_t status_mask       = 0x0F;
inline constexpr unsigned nibble_bits           = 4;
inline constexpr unsigned byte_bits             = 8;
inline constexpr std::uint8_t nibble_mask       = 0x0F;

// The points of one report, in the order the chip gave them (which is not the order of the fingers).
struct report_of_points {
  std::array<crui::point, report_points> at{};
  std::size_t count = 0;
  bool ok           = false;  // the acknowledge was there: otherwise the chip had no report to give

  constexpr std::span<const crui::point> points() const noexcept { return {at.data(), count}; }
};

// The chip counts from the other corner: a coordinate is `across` less than the raw one, kept on the panel.
constexpr report_of_points points_of(std::span<const std::uint8_t, report_bytes> report, int across) noexcept {
  report_of_points out;
  if (report[ack_at] != report_ack) return out;
  out.ok                  = true;
  const std::size_t given = std::min<std::size_t>(report[count_at] & count_mask, report_points);
  for (std::size_t i = 0; i < given; ++i) {
    const std::uint8_t* p = &report[i * point_bytes + (i != 0 ? second_point_extra : 0)];
    if ((p[0] & status_mask) != report_status) continue;
    const int x = (p[1] << nibble_bits) | (p[3] >> nibble_bits);
    const int y = (p[2] << nibble_bits) | (p[3] & nibble_mask);
    out.at[out.count++] = {std::clamp(across - x, 0, across - 1), std::clamp(across - y, 0, across - 1)};
  }
  return out;
}

// Where a point lies once the picture is turned by a quarter, so that what was its right edge is its top.
constexpr crui::point turned(crui::point at, int across) noexcept { return {at.y, across - 1 - at.x}; }

// The same for every finger of a report.
constexpr report_of_points report_turned(report_of_points report, int across) noexcept {
  for (crui::point& at : report.at) at = turned(at, across);
  return report;
}

}  // namespace board
