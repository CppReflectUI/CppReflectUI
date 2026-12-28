// crui::features_json: a program's features and journeys as the document that other tools read.
//
// editor-check: skip, the document is made from tables that reflection makes: the stubs have none
#include <crui/features.hpp>
#include <crui/features_json.hpp>

#include <cstdio>
#include <string>
#include <string_view>

namespace {

struct features {
  struct basket {
    static constexpr crui::feature about{.title = "The basket", .tells = "What the buyer has \"chosen\"."};
    static constexpr crui::use_case add{.says = "A tap on a thing puts it into the basket"};
    static constexpr crui::edge_case empty{.says = "An empty basket says so"};
    static constexpr crui::edge_case smell{.says = "The basket smells of apples",
                                           .proof = crui::unverified<"needs a nose">};
  };
  struct till {
    static constexpr crui::feature about{.title = "The till", .tells = "Where the buyer pays."};
    static constexpr crui::use_case pay{.says = "The sum is paid"};
  };
  struct lamp {
    static constexpr crui::feature about{
      .title = "The lamp", .tells = "A lamp over the door.", .chapter = crui::no_chapter<"nobody \"uses\" it">};
    static constexpr crui::use_case lit{.says = "The lamp is lit while the shop is open"};
  };
};

int a_sale(int things) { return things; }

struct journeys {
  static constexpr crui::journey<&a_sale, features::basket::add, features::till::pay, features::lamp::lit> sale{
    .title = "A sale"};
  static constexpr crui::journey<&a_sale, features::basket::empty> nothing{.title = "Nothing chosen"};
  static constexpr crui::journey<&a_sale, features::till::pay> fast_sale{
    .title = "A sale in a hurry", .place = crui::on_desk<"faster than a till's frame">};
};

static_assert(crui::every_case_is_verified<features, journeys>());

constexpr std::string_view expected = R"({
  "$schema": "https://raw.githubusercontent.com/CppReflectUI/CppReflectUI/main/docs/reference/features.schema.json",
  "format": "cppreflectui.features",
  "version": 1,
  "features": [
    {"id": "basket", "title": "The basket", "tells": "What the buyer has \"chosen\".", "cases": [
      {"id": "basket.add", "kind": "use", "says": "A tap on a thing puts it into the basket", "scenarios": ["sale"]},
      {"id": "basket.empty", "kind": "edge", "says": "An empty basket says so", "scenarios": ["nothing"]},
      {"id": "basket.smell", "kind": "edge", "says": "The basket smells of apples", "scenarios": [], "unverified": "needs a nose"}
    ]},
    {"id": "till", "title": "The till", "tells": "Where the buyer pays.", "cases": [
      {"id": "till.pay", "kind": "use", "says": "The sum is paid", "scenarios": ["sale", "fast_sale"]}
    ]},
    {"id": "lamp", "title": "The lamp", "tells": "A lamp over the door.", "no_chapter": "nobody \"uses\" it", "cases": [
      {"id": "lamp.lit", "kind": "use", "says": "The lamp is lit while the shop is open", "scenarios": ["sale"]}
    ]}
  ],
  "scenarios": [
    {"name": "sale", "title": "A sale", "verifies": ["basket.add", "till.pay", "lamp.lit"], "board": true},
    {"name": "nothing", "title": "Nothing chosen", "verifies": ["basket.empty"], "board": true},
    {"name": "fast_sale", "title": "A sale in a hurry", "verifies": ["till.pay"], "board": false, "why": "faster than a till's frame"}
  ]
}
)";

int failures = 0;
void check(bool held, const char* what) {
  if (held) return;
  std::printf("FAILED: %s\n", what);
  ++failures;
}

void the_document_holds_every_feature_case_and_journey() {
  //! [document]
  const std::string document = crui::features_json<features, journeys>();
  //! [document]
  if (document != expected) std::printf("%s", document.c_str());
  check(document == expected, "the document is the expected one, character for character");
}

// A text of a program may hold what JSON writes another way.
void a_text_is_written_as_json_reads_it(char tab) {
  const std::string text = std::string{"a\"b\\c"} + tab + "d";
  check(crui::detail::text_as_json(text) == R"("a\"b\\c\u0009d")", "a quote, a backslash and a tab are escaped");
  check(crui::detail::text_as_json(std::string{'\x1f', ' ', '~'}) == "\"\\u001f ~\"", "the space is the first plain one");
  check(crui::detail::text_as_json("") == "\"\"", "an empty text is two quotes");
}

void a_program_without_features_is_two_empty_lists() {
  const std::string document = crui::detail::features_document({}, {}, {});
  check(document.contains("\"features\": [\n\n  ]"), "no feature");
  check(document.contains("\"scenarios\": [\n\n  ]"), "no scenario");
}

}  // namespace

int main(int count, char**) {
  the_document_holds_every_feature_case_and_journey();
  a_text_is_written_as_json_reads_it(static_cast<char>('\t' + count - 1));
  a_program_without_features_is_two_empty_lists();
  return failures == 0 ? 0 : 1;
}
