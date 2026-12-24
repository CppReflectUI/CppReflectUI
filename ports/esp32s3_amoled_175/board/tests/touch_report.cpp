// A host check of the touch chip's report: the layout is the one measured on the board, here written and read
// at run time, so that the reading is not only the compiler's.
#include "touch_report.hpp"

#include <cstdio>

namespace {

constexpr int across = 466;

// A point as the chip writes it, for the raw coordinates (x, y).
void write_point(std::uint8_t* p, int x, int y) {
  p[0] = board::report_status;
  p[1] = static_cast<std::uint8_t>(x >> board::nibble_bits);
  p[2] = static_cast<std::uint8_t>(y >> board::nibble_bits);
  p[3] = static_cast<std::uint8_t>(((x & board::nibble_mask) << board::nibble_bits) | (y & board::nibble_mask));
}

std::array<std::uint8_t, board::report_bytes> report_of(int count, int x0, int y0, int x1, int y1) {
  std::array<std::uint8_t, board::report_bytes> r{};
  r[board::count_at] = static_cast<std::uint8_t>(count | 0x80);  // the high bit is no part of the count
  r[board::ack_at]   = board::report_ack;
  if (count > 0) write_point(&r[0], x0, y0);
  if (count > 1) write_point(&r[board::point_bytes + board::second_point_extra], x1, y1);
  return r;
}

int failures = 0;
void check(bool ok, int line) {
  if (!ok) std::printf("touch_report.cpp:%d: check failed\n", line), ++failures;
}
#define CHECK(x) check((x), __LINE__)

}  // namespace

int main() {
  const auto none = board::points_of(report_of(0, 0, 0, 0, 0), across);
  CHECK(none.ok && none.count == 0 && none.points().empty());

  const auto one = board::points_of(report_of(1, 100, 200, 0, 0), across);
  CHECK(one.ok && one.count == 1 && one.at[0].x == across - 100 && one.at[0].y == across - 200);

  const auto two = board::points_of(report_of(2, 100, 200, 300, 40), across);
  CHECK(two.count == 2 && two.at[0].x == across - 100 && two.at[1].x == across - 300 && two.at[1].y == across - 40);

  // The picture turned by a quarter: its old right edge is its top, its old top the left edge.
  CHECK(board::turned({across - 1, 0}, across) == crui::point(0, 0));
  CHECK(board::turned({0, across - 1}, across) == crui::point(across - 1, across - 1));
  const auto both = board::report_turned(two, across);
  CHECK(both.ok && both.count == 2 && both.at[0] == board::turned(two.at[0], across) && both.at[1] == board::turned(two.at[1], across));

  // A third finger the chip counts is not read: two is what the panel follows.
  CHECK(board::points_of(report_of(3, 100, 200, 300, 40), across).count == 2);

  // A raw coordinate past the panel is kept on it, at both ends.
  const auto edge = board::points_of(report_of(2, 0, 0, 465 + 100, 465 + 100), across);
  CHECK(edge.at[0].x == across - 1 && edge.at[0].y == across - 1 && edge.at[1].x == 0 && edge.at[1].y == 0);

  // A point whose status is not a touch is not a finger.
  auto lifting = report_of(2, 100, 200, 300, 40);
  lifting[board::point_bytes + board::second_point_extra] = 0;
  const auto lifted = board::points_of(lifting, across);
  CHECK(lifted.count == 1 && lifted.at[0].x == across - 100);

  // No acknowledge: the chip had nothing to say, and the report is not read.
  auto silent = report_of(2, 100, 200, 300, 40);
  silent[board::ack_at] = 0;
  CHECK(!board::points_of(silent, across).ok && board::points_of(silent, across).count == 0);

  if (failures == 0) std::puts("ok");
  return failures == 0 ? 0 : 1;
}
