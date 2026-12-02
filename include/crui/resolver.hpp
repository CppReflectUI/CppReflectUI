#pragma once

// A resolver document of the Design Tokens Format 2025.10 read by the compiler (docs/tokens.md, "Read a resolver
// document"):
//
//   inline constexpr crui::token_files files{crui::token_file<"tokens.json", tokens_json>, crui::signal::day_file,
//                                          crui::signal::dark_file};
//   constexpr auto day = crui::resolved_tokens<resolver_json, files, {.mode = "day"}>;
//
// Not part of <crui/crui.hpp>: its reader cost a file that includes only the core about 0.1 G instructions.

#include <crui/detail/missing.hpp>
#include <crui/detail/api.hpp>
#include <crui/json.hpp>
#include <crui/tokens.hpp>

#include <cstddef>
#include <meta>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace crui::detail {
// This header is read: see crui/detail/missing.hpp.
template <>
inline constexpr bool included<"crui/resolver.hpp"> = true;
}  // namespace crui::detail

namespace crui {

namespace detail {

// The name of a context of a modifier, as a template argument: {.mode = "day"}.
inline constexpr std::size_t most_context_name = 32;

struct context_name {
  char text[most_context_name]{};

  consteval context_name() = default;
  template <std::size_t N>
  consteval context_name(const char (&name)[N]) {  // NOLINT: implicit on purpose
    if (N > most_context_name) fail("crui::resolved_tokens: the name of a context has at most 31 characters");
    for (std::size_t i = 0; i < N; ++i) text[i] = name[i];
  }
  constexpr std::string_view sv() const { return {text}; }
};

[[noreturn]] consteval void resolver_fail(std::string_view what) { fail("crui::resolved_tokens: " + str(what)); }

template <const auto& Resolver>
consteval json::value resolver_root() {
  const auto v = json::value::parse(token_text<Resolver>());
  if (!v || !v->is(json::kind::object)) resolver_fail("the resolver document is not a JSON object");
  return *v;
}

// The modifier or set that an entry of resolutionOrder names: {"$ref": "#/modifiers/mode"}, or the entry itself.
consteval json::value resolver_item(json::value root, json::value entry) {
  const auto ref = entry["$ref"].string();
  if (ref.empty()) return entry;
  if (!ref.starts_with("#/"sv))
    resolver_fail("resolutionOrder names '" + str(ref) + "'. It names a set or a modifier of this document: \"#/sets/<name>\" or \"#/modifiers/<name>\"");
  json::value at = root;
  std::string_view rest = ref.substr(2);
  while (!rest.empty()) {
    const auto slash = rest.find('/');
    at = at[rest.substr(0, slash)];
    rest = slash == std::string_view::npos ? std::string_view{} : rest.substr(slash + 1);
  }
  if (!at.is(json::kind::object)) resolver_fail("resolutionOrder names '" + str(ref) + "', which this document does not hold");
  return at;
}

// A modifier holds its contexts under "contexts", as the Resolver Module 2025.10 writes it.
consteval void check_modifier(std::string_view name, json::value modifier) {
  if (modifier["context"] && !modifier["contexts"])
    resolver_fail("the modifier '" + str(name) + "' has \"context\". The Resolver Module 2025.10 writes \"contexts\"");
  if (!modifier["contexts"].is(json::kind::object))
    resolver_fail("the modifier '" + str(name) + "' has no \"contexts\" object");
}

// The modifiers of the document, by name: those under "modifiers", and those written in resolutionOrder with a "name".
consteval std::vector<std::pair<std::string_view, json::value>> resolver_modifiers(json::value root) {
  std::vector<std::pair<std::string_view, json::value>> out;
  for (const json::member m : root["modifiers"].members()) out.push_back({m.key, json::value{m.text}});
  for (const json::value entry : root["resolutionOrder"].elements())
    if (entry["$ref"].string().empty() && entry["contexts"]) out.push_back({entry["name"].string(), entry});
  for (const auto& [name, modifier] : out) check_modifier(name, modifier);
  return out;
}

consteval std::vector<std::meta::info> resolver_input_specs(json::value root) {
  std::vector<std::meta::info> specs;
  for (const auto& [name, modifier] : resolver_modifiers(root))
    specs.push_back(std::meta::data_member_spec(^^context_name, {.name = token_member_name(name)}));
  return specs;
}

// The inputs of the resolver document `Resolver`: a context name for each modifier, by the modifier's name.
template <const auto& Resolver>
struct resolver_inputs_of<Resolver, true> {
  struct type;
  consteval { std::meta::define_aggregate(^^type, resolver_input_specs(resolver_root<Resolver>())); }
};

// The context that the input `given` chooses of `modifier`, or its default.
consteval json::value chosen_context(std::string_view name, json::value modifier, std::string_view given) {
  const auto contexts = modifier["contexts"];
  if (given.empty()) given = modifier["default"].string();
  if (given.empty())
    resolver_fail("the modifier '" + str(name) + "' has no default, and no context is given: write {." + token_member_name(name) +
                  " = \"<context>\"}");
  if (const auto c = contexts[given]) return c;
  std::string known;
  for (const json::member m : contexts.members()) known += (known.empty() ? "'" : ", '") + str(m.key) + "'";
  resolver_fail("the modifier '" + str(name) + "' has no context '" + str(given) + "'. Its contexts are " + known);
}

// The file named `path` in `files`, or a message that lists the files the program gives.
consteval std::meta::info file_named(const token_files& files, std::string_view path) {
  for (std::size_t i = 0; i < files.count; ++i)
    if (files.files[i].path == path) return files.files[i].document;
  std::string known;
  for (std::size_t i = 0; i < files.count; ++i) known += (known.empty() ? "'" : ", '") + str(files.files[i].path) + "'";
  resolver_fail("the resolver names the file '" + str(path) + "', and crui::token_files holds no file of that name. It holds " +
                (known.empty() ? "none" : known) + ". Add crui::token_file<\"" + str(path) + "\", <its array>>");
}

consteval void add_sources(std::vector<std::meta::info>& out, const token_files& files, json::value sources) {
  for (const json::value source : sources.elements()) {
    const auto ref = source["$ref"].string();
    if (ref.empty() || ref.starts_with("#"sv))
      resolver_fail("a source of a set or a context is {\"$ref\": \"<file>.json\"}: tokens written in the resolver itself are not read yet");
    out.push_back(file_named(files, ref));
  }
}

// The files of one reading, in the resolver's order: a later file wins on the same path (Resolver Module 4.1.6).
template <class Inputs>
consteval std::vector<std::meta::info> resolved_files(json::value root, const token_files& files, const Inputs& in) {
  std::vector<std::string_view> given;
  template for (constexpr auto m : std::define_static_array(
                    std::meta::nonstatic_data_members_of(^^Inputs, std::meta::access_context::unchecked())))
    given.push_back(in.[:m:].sv());
  const auto modifiers = resolver_modifiers(root);
  std::vector<std::meta::info> out;
  for (const json::value entry : root["resolutionOrder"].elements()) {
    const auto item = resolver_item(root, entry);
    if (item["contexts"]) {
      for (std::size_t i = 0; i < modifiers.size(); ++i)
        if (modifiers[i].second.text().data() == item.text().data())
          add_sources(out, files, chosen_context(modifiers[i].first, item, given[i]));
    } else {
      add_sources(out, files, item["sources"]);
    }
  }
  if (out.empty()) resolver_fail("the resolver's resolutionOrder names no file");
  if (out.size() > most_token_references + 1)
    resolver_fail("one reading of the resolver has " + decimal(out.size()) + " files; a token file refers to at most four");
  return out;
}

// tokens_over of the last file over the ones before it, the last before the first: what "a later file wins" means.
template <const auto& Resolver, const token_files& Files, class Inputs>
consteval std::meta::info resolved_reading(const Inputs& in) {
  const auto order = resolved_files(resolver_root<Resolver>(), Files, in);
  std::vector<std::meta::info> args{order.back()};
  for (std::size_t i = order.size() - 1; i-- > 0;) args.push_back(order[i]);
  return std::meta::substitute(^^tokens_over, args);
}

}  // namespace detail


// The design tokens that the resolver document `Resolver` (Design Tokens Format 2025.10, Resolver Module) gives for
// the contexts `In`, one for each modifier, by the modifier's name:
//
//   inline constexpr crui::token_files files{crui::token_file<"tokens.json", tokens_json>, crui::signal::day_file,
//                                          crui::signal::dark_file};
//   constexpr auto day = crui::resolved_tokens<resolver_json, files, {.mode = "day"}>;
//
// A file the resolver names is found in `Files` by the path the resolver writes. The last file of the resolver's
// order is the project's: the result is crui::tokens_over of that file over the files before it, a later file first.
template <const auto& Resolver, const auto& Files, detail::resolver_inputs<Resolver> In>
  requires detail::resolver_arguments<decltype(Resolver), decltype(Files)> && detail::included<"crui/resolver.hpp">
inline constexpr auto resolved_tokens<Resolver, Files, In> = [:detail::resolved_reading<Resolver, Files>(In):];


}  // namespace crui
