// A calculator of whole numbers: sixteen keys and the result. A sum that leaves nine digits, and
// a division by nothing, show dashes until C.
#include "now.hpp"
#include "pages.hpp"

#include "../design/design.hpp"
#include "../design/fonts.hpp"
#include "../state.hpp"

#include <crui/crui.hpp>
#include <crui/look.hpp>
#include <crui/shown.hpp>
#include <cstdint>
#include <cstdio>

namespace watch {
namespace {

using namespace crui::units;

//! [sums]
constexpr std::int64_t largest = 999'999'999;
constexpr int ten              = 10;

constinit std::int64_t kept  = 0;  // the left side of the sum
constinit std::int64_t typed = 0;  // the number being typed
constinit char waiting       = 0;  // the sign that waits for its right side, or none
constinit bool typing        = false;
constinit bool failed        = false;

char reading[sizeof "-999999999"];
constinit crui::state<const char*> shown{"0"};

void show(std::int64_t number) {
  if (failed) {
    shown = "---";
    return;
  }
  std::snprintf(reading, sizeof reading, "%lld", static_cast<long long>(number));
  shown = reading;
}

std::int64_t worked_out(std::int64_t left, char sign, std::int64_t right) {
  if (sign == '+') return left + right;
  if (sign == '-') return left - right;
  if (sign == 'x') return left * right;
  if (right == 0) {
    failed = true;
    return 0;
  }
  return left / right;
}

// The left side takes the waiting sign and the typed number, or is the typed number.
void work_out() {
  kept = waiting != 0 ? worked_out(kept, waiting, typed) : typed;
  if (kept > largest || kept < -largest) failed = true;
}

void digit(int d) {
  if (!typing) typed = 0;
  typing = true;
  if (typed <= largest / ten) typed = typed * ten + d;
  show(typed);
}

void sign(char next) {
  if (typing || waiting == 0) work_out();
  waiting = next;
  typing  = false;
  show(kept);
}

void equals() {
  if (waiting == 0) return;
  work_out();
  waiting = 0;
  typed   = kept;
  typing  = false;
  show(kept);
}

void clear() {
  kept = typed = 0;
  waiting      = 0;
  typing = failed = false;
  show(0);
}

constexpr auto key(const char* name, crui::tree_handler auto pressed) {
  return crui::button(
    {.style = crui::look<"key">, .on_clicked = pressed},
    crui::label({.align = "center", .text = name, .style = title_text})
  );
}

template <int D>
constexpr auto digit_key(const char* name) {
  return key(name, [] { digit(D); });
}

template <char Sign>
constexpr auto sign_key(const char* name) {
  return key(name, [] { sign(Sign); });
}

constexpr auto row(crui::tree_node auto... keys) {
  return crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"key-row">}, keys...
  );
}

constexpr auto sums = crui::group(
  {.scroll_dir = "none", .style = crui::look<"page">, .on_swiped = &swiped_down}, now,
  crui::label({.text = crui::bind(shown), .style = crui::look<"sum"> | numeral_text}),
  crui::group(
    {.size = {crui::size_content, crui::size_content}, .style = crui::look<"keys">},
    row(digit_key<7>("7"), digit_key<8>("8"), digit_key<9>("9"), sign_key<'/'>("/")),
    row(digit_key<4>("4"), digit_key<5>("5"), digit_key<6>("6"), sign_key<'x'>("x")),
    row(digit_key<1>("1"), digit_key<2>("2"), digit_key<3>("3"), sign_key<'-'>("-")),
    row(key("C", &clear), digit_key<0>("0"), key("=", &equals), sign_key<'+'>("+"))
  ),
  crui::group({.scroll_dir = "none", .style = crui::look<"edge">, .on_swiped = &swiped_down})
);
//! [sums]

}  // namespace

constinit const crui::page sums_page = crui::page_of<sums>;

const char* sums_result() { return shown.get(); }

}  // namespace watch
