// The value types and the helpers behind props are compile-time code, so their
// tests are static assertions.
#include <crui/crui.hpp>

#include <concepts>
#include <cstdio>
#include <meta>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace crui::units;
using std::string_view;

// A text binding format becomes LVGL's printf form. Only "{}" is the place of the
// value; a brace on its own is plain text, and a percent sign is escaped.
static_assert(string_view(crui::text_format("{} km/h").printf) == "%d km/h");
static_assert(string_view(crui::text_format("n={}").printf) == "n=%d");
static_assert(string_view(crui::text_format("{}% of 100%").printf) == "%d%% of 100%%");
static_assert(string_view(crui::text_format("x} {a ~} {~ {}").printf) == "x} {a ~} {~ %d");

// How an error message says what to write for a type.
static_assert(crui::detail::how_to_write(^^crui::angle) == "an angle in whole degrees (90 * crui::deg)");
static_assert(crui::detail::how_to_write(^^crui::decidegrees) ==
              "an angle (90 * crui::deg, or 22.5 * crui::deg with tenths of a degree)");
static_assert(crui::detail::how_to_write(^^crui::duration) == "a time (300 * crui::ms)");
static_assert(crui::detail::how_to_write(^^crui::opa) == "an opacity (50 * crui::pct)");
static_assert(crui::detail::how_to_write(^^crui::strict<bool>) == "true or false");
static_assert(crui::detail::how_to_write(^^crui::strict<int>) == "a whole number (not bool, not floating point)");
static_assert(crui::detail::how_to_write(^^crui::styled<crui::decidegrees>) ==
              "a design token (for example tok.space.md) or crui::raw(...), holding an angle "
              "(90 * crui::deg, or 22.5 * crui::deg with tenths of a degree)");
static_assert(crui::detail::how_to_write(^^crui::styled<crui::angle>) ==
              "a design token (for example tok.space.md) or crui::raw(...), holding an angle in whole degrees "
              "(90 * crui::deg)");
static_assert(crui::detail::how_to_write(^^double) == "double");
static_assert(crui::detail::how_to_write_unit(^^double).empty());

// The unit of a number is taken from the name of the property or of its parameter.
static_assert(crui::detail::unit_of("bg_opa", "value") == ^^crui::opa);
static_assert(crui::detail::unit_of("value", "opa") == ^^crui::opa);
static_assert(crui::detail::unit_of("rotation", "value") == ^^crui::angle);
static_assert(crui::detail::unit_of("value", "start_angle") == ^^crui::angle);
static_assert(crui::detail::unit_of("transform_skew_x", "value") == ^^crui::angle);
static_assert(crui::detail::is_angle_name("rotation", "") && crui::detail::is_angle_name("", "angle"));
static_assert(crui::detail::is_angle_name("skew_y", "v") && !crui::detail::is_angle_name("scale", "v"));
static_assert(crui::detail::unit_of("anim_duration", "value") == ^^crui::duration);
static_assert(crui::detail::unit_of("pos", "x") == ^^crui::horizontal);
static_assert(crui::detail::unit_of("pos", "y") == ^^crui::vertical);
static_assert(crui::detail::unit_of("value", "value") == std::meta::info{});
static_assert(crui::detail::has("bg_opa", "opa") && !crui::detail::has("bg", "opa"));
static_assert(crui::detail::is_keyword("long") && !crui::detail::is_keyword("long_mode"));

// Sorting by name.
struct item {
  string_view name;
};
consteval bool sorts() {
  std::vector<item> items{{"c"}, {"a"}, {"b"}, {"a"}};
  crui::detail::sort_by_name(items);
  return items[0].name == "a" && items[1].name == "a" && items[2].name == "b" && items[3].name == "c";
}
static_assert(sorts());

// A property value can be copied, also from a variable that is not const.
constexpr bool copies() {
  crui::arg<crui::strict<int>> a{7};
  crui::arg<crui::strict<int>> b{a};
  return b.set && b.v.v0 == 7;
}
static_assert(copies());

// The members of a generated struct are numbered in decimal: k0 ... k9, k10, k11.
static_assert(crui::detail::decimal(0) == "0" && crui::detail::decimal(9) == "9");
static_assert(crui::detail::decimal(10) == "10" && crui::detail::decimal(19) == "19");
static_assert(crui::detail::decimal(120) == "120");

// A number token for an opacity is a share from 0 to 1, rounded to whole percent.
constexpr crui::token<double> number(double v) { return {v, crui::detail::from_design_tokens{}}; }
static_assert(crui::styled<crui::opa>{number(1.0)}.raw() == 255);
static_assert(crui::styled<crui::opa>{number(0.996)}.raw() == 255);
static_assert(crui::styled<crui::opa>{number(0.494)}.raw() == crui::opa{49 * pct}.raw());

// A number token for a whole-number value must be whole.
static_assert(crui::styled<crui::angle>{number(90.0)}.raw() == 90);
static_assert(crui::styled<crui::angle>{number(-90.0)}.raw() == -90);
static_assert(crui::detail::whole_number<int>(0.0) == 0 && crui::detail::whole_number<std::int8_t>(-7.0) == -7);

// A number token for an angle in tenths of a degree is a number of degrees.
static_assert(crui::styled<crui::decidegrees>{number(22.5)}.raw() == 225);
static_assert(crui::styled<crui::decidegrees>{number(-90.0)}.raw() == -900);
static_assert(crui::detail::made_from_number<crui::decidegrees> && !crui::detail::made_from_number<crui::angle>);
static_assert(!crui::detail::made_from_number<int> && !crui::detail::made_from_number<crui::length>);
// It also takes an angle that is not a token, marked as such, of either kind.
static_assert(crui::styled<crui::decidegrees>{crui::raw(22.5 * deg)}.raw() == 225);
static_assert(crui::styled<crui::decidegrees>{crui::raw(90 * deg)}.raw() == 900);
static_assert(!std::constructible_from<crui::styled<crui::angle>, crui::raw_value<crui::decidegrees>>);
static_assert(!std::constructible_from<crui::styled<crui::decidegrees>, const crui::token<crui::length>&>);

// A whole-number token is only for a value whose raw form is an integer.
struct ratio {
  constexpr double raw() const { return 0; }
};
static_assert(std::constructible_from<crui::styled<crui::angle>, const crui::token<double>&>);
static_assert(!std::constructible_from<crui::styled<ratio>, const crui::token<double>&>);

// The message for a wrong value says what was given, or that nothing was.
constexpr string_view gave_nothing = crui::detail::wrong_value<crui::angle>::message<>();
constexpr string_view gave_an_int = crui::detail::wrong_value<crui::angle>::message<int>();
static_assert(gave_nothing.ends_with("You gave nothing."));
// Searched as a std::string: with -fsanitize=undefined, GCC 16 does not treat a search
// in a view of a static string as a constant.
static_assert(gave_an_int.ends_with("You gave int.") &&
              crui::detail::str(gave_an_int).find("nothing") == std::string::npos);

// A plain value is an integer, bool or enum, and not a character.
enum class gear { low, high };
static_assert(crui::detail::is_plain_value_type(^^int) && crui::detail::is_plain_value_type(^^bool));
static_assert(crui::detail::is_plain_value_type(^^gear));
static_assert(!crui::detail::is_plain_value_type(^^char) && !crui::detail::is_plain_value_type(^^char8_t));
static_assert(!crui::detail::is_plain_value_type(^^double));

// A named value is a class with exactly one public member that is a plain value.
struct one_member {
  int value;
};
struct two_members {
  int a;
  int b;
};
struct no_members {};
class hidden_member {
  int value = 0;
};
struct real_member {
  double value;
};
static_assert(crui::detail::strong_value<one_member>);
static_assert(!crui::detail::strong_value<two_members> && !crui::detail::strong_value<no_members>);
static_assert(!crui::detail::strong_value<hidden_member> && !crui::detail::strong_value<real_member>);
static_assert(!crui::detail::strong_value<int>);

// A unit is inferred from a parameter's name for a number, never for a bool.
[[maybe_unused]] void set_width(lv_obj_t*, [[maybe_unused]] bool width, [[maybe_unused]] int32_t height,
                                [[maybe_unused]] int count) {}
consteval std::meta::info type_for(string_view prop, std::size_t parameter) {
  return crui::detail::value_type(^^set_width, prop, std::meta::parameters_of(^^set_width)[parameter]);
}
static_assert(type_for("width", 1) == ^^crui::strict<bool>);
static_assert(type_for("height", 2) == crui::detail::unit_of("height", "height"));
static_assert(type_for("height", 2) != ^^crui::strict<int32_t>);
static_assert(type_for("count", 3) == ^^crui::strict<int>);

}  // namespace

int main() { std::printf("ok\n"); }
