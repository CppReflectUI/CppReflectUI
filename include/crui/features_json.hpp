#pragma once

// The features and journeys of a program as one JSON document, for the tools that are no C++:
//
//   std::puts(crui::features_json<features, journeys>().c_str());
//
// A small program of the project prints it, the file is committed beside the program, and a test fails when
// the two differ. The document holds what the code declares and nothing a run finds out: no result, date or
// commit. Its form is docs/reference/features.schema.json.
//
// The text is put together when the program runs: the compiler makes the tables of crui/features.hpp and
// nothing more. It allocates, so it is for a program of the desk, and the header is included one by one.

#include "features.hpp"

#include <concepts>
#include <functional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace crui {

namespace detail {

// A journey without its function, which is all a document says of it. Its texts are those of the compiler's
// table, which has static storage.
struct journey_text {
  std::string_view name;       // NOLINT(custom-scudoai-copy-view-member)
  std::string_view title;      // NOLINT(custom-scudoai-copy-view-member)
  std::string_view desk_only;  // NOLINT(custom-scudoai-copy-view-member)
};

inline constexpr std::string_view features_schema =
  "https://raw.githubusercontent.com/CppReflectUI/CppReflectUI/main/docs/reference/features.schema.json";
inline constexpr std::string_view features_format = "cppreflectui.features";
inline constexpr std::string_view json_hex_digits = "0123456789abcdef";
inline constexpr char first_printable = ' ';
inline constexpr unsigned bits_of_a_digit = 4;
inline constexpr unsigned last_digit = 0xF;

// A character as JSON writes it inside a text.
inline void put_json_char(std::string& out, char c) {
  const auto code = static_cast<unsigned char>(c);
  if (c == '"' || c == '\\') {
    out += '\\';
    out += c;
  } else if (c < first_printable) {
    out += "\\u00";
    out += json_hex_digits[code >> bits_of_a_digit];
    out += json_hex_digits[code & last_digit];
  } else {
    out += c;
  }
}

inline std::string text_as_json(std::string_view text) {
  std::string out{'"'};
  for (const char c : text) put_json_char(out, c);
  out += '"';
  return out;
}

inline std::string json_member(std::string_view key, std::string_view text) {
  return text_as_json(key) + ": " + text_as_json(text);
}

// The rows that `row` makes of `rows`, with `between` between two of them.
template <std::ranges::input_range Rows, std::invocable<std::ranges::range_reference_t<Rows>> Row>
std::string rows_joined(Rows&& rows, std::string_view between, Row row) {
  std::string out;
  for (auto&& one : rows) {
    if (!out.empty()) out += between;
    out += std::invoke(row, one);
  }
  return out;
}

inline std::string case_id(std::string_view feature, std::string_view name) {
  return std::string{feature} + "." + std::string{name};
}

inline std::string json_list(std::span<const std::string> names) {
  return "[" + rows_joined(names, ", ", [](const std::string& name) { return text_as_json(name); }) + "]";
}

// The journeys that verify a case, by their names.
inline std::vector<std::string> journeys_of(const traced_case& one, std::span<const traced_link> links) {
  return links | std::views::filter([&](const traced_link& link) {
    return std::string_view{link.feature} == one.feature && std::string_view{link.name} == one.name;
  }) |
         std::views::transform([](const traced_link& link) { return std::string{link.journey}; }) |
         std::ranges::to<std::vector>();
}

// The cases a journey verifies, by their ids.
inline std::vector<std::string> cases_of(std::string_view journey, std::span<const traced_link> links) {
  return links | std::views::filter([&](const traced_link& link) { return std::string_view{link.journey} == journey; }) |
         std::views::transform([](const traced_link& link) { return case_id(link.feature, link.name); }) |
         std::ranges::to<std::vector>();
}

inline std::string case_row(const traced_case& one, std::span<const traced_link> links) {
  std::string row = "      {" + json_member("id", case_id(one.feature, one.name)) + ", " +
                    json_member("kind", one.edge ? "edge" : "use") + ", " + json_member("says", one.says) +
                    ", \"scenarios\": " + json_list(journeys_of(one, links));
  if (one.unverified) row += ", " + json_member("unverified", one.why);
  return row + "}";
}

// A feature and its cases: `its` are the rows of one feature, which stand together in the table.
inline std::string feature_row(std::span<const traced_case> its, std::span<const traced_link> links) {
  const traced_case& first = its.front();
  const std::string_view why{first.no_chapter};
  return "    {" + json_member("id", first.feature) + ", " + json_member("title", first.title) + ", " +
         json_member("tells", first.tells) + (why.empty() ? "" : ", " + json_member("no_chapter", why)) +
         ", \"cases\": [\n" +
         rows_joined(its, ",\n", [&](const traced_case& one) { return case_row(one, links); }) + "\n    ]}";
}

inline std::string scenario_row(const journey_text& one, std::span<const traced_link> links) {
  std::string row = "    {" + json_member("name", one.name) + ", " + json_member("title", one.title) +
                    ", \"verifies\": " + json_list(cases_of(one.name, links)) +
                    ", \"board\": " + (one.desk_only.empty() ? "true" : "false");
  if (!one.desk_only.empty()) row += ", " + json_member("why", one.desk_only);
  return row + "}";
}

inline std::string features_document(std::span<const traced_case> cases, std::span<const journey_text> journeys,
                                     std::span<const traced_link> links) {
  const auto of_one_feature = [](const traced_case& a, const traced_case& b) {
    return std::string_view{a.feature} == b.feature;
  };
  return "{\n  " + json_member("$schema", features_schema) + ",\n  " + json_member("format", features_format) +
         ",\n  \"version\": 1,\n  \"features\": [\n" +
         rows_joined(cases | std::views::chunk_by(of_one_feature), ",\n",
                [&](auto&& its) { return feature_row({its.begin(), its.end()}, links); }) +
         "\n  ],\n  \"scenarios\": [\n" +
         rows_joined(journeys, ",\n", [&](const journey_text& one) { return scenario_row(one, links); }) + "\n  ]\n}\n";
}

}  // namespace detail

// The features in the struct `Features` and the journeys in the struct `Journeys`, as one JSON document
// that ends with a line break.
template <class Features, class Journeys>
std::string features_json() {
  const std::vector<detail::journey_text> journeys =
    traced_journeys<Journeys> | std::views::transform([](const auto& one) {
      return detail::journey_text{.name = one.name, .title = one.title, .desk_only = one.desk_only};
    }) |
    std::ranges::to<std::vector>();
  return detail::features_document(traced_cases<Features>, journeys, traced_links<Features, Journeys>);
}

}  // namespace crui
