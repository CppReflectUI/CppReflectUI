# Token references across files: a project's tokens that name Signal's

Status: design note, nothing built. Written 2026-11-28 for the owner's request "a project's token file refers to another file's tokens instead of copying them". Questions for the owner are at the end.

Marks follow `README.md`: `source` (read in this session), `source (fetch)` (a page read through a fetch tool), `summary` (a fetch tool's summary of a part it did not quote), `reasoned`, `measured`.

## The need, from the coffee machine

Step 5 of the coffee tutorial (`examples/coffee/5-design/tokens.json`) copies Signal's colours into the project file today: `color.muted` is `#8a7363` there, written out by hand. The owner wants the project file to say `{color.muted}` and mean Signal's token. `source`

The coffee v2 screens want more than one value: a group of the project (`tile`, `page`, ...) takes its colour from Signal's `day.json` in day mode and from `dark.json` in dark mode, and `crui::mode_look<"tile">` follows the mode. Today `crui::mode_look` needs one token file for each mode that holds the groups itself (`detail::entries_of_look` reads `look<Paths, D>` for each design, `check_pair` compares their shapes, `include/crui/mode_look.hpp`). So a project that wants its tiles in both modes writes two project files that differ only in the colours they copied from Signal. `source`

What the coffee project would write, with references:

```json
{
  "tile": {
    "bg_color": {"$type": "color", "$value": "{color.surface}"},
    "border_color": {"$type": "color", "$value": "{color.line}"},
    "radius": {"$type": "dimension", "$value": {"value": 12, "unit": "px"}}
  },
  "page": {
    "bg_color": {"$type": "color", "$value": "{color.ground}"}
  }
}
```

`color.surface`, `color.line` and `color.ground` are in both `include/crui/signal/day.json` and `dark.json` (the two files have one shape, written by `tools/signal_tokens.py`). The one project file, read once against `day.json` and once against `dark.json`, gives two designs of one shape: exactly what `crui::mode_look` takes today. `source` for the files, `reasoned` for the fit.

## What the Design Tokens Format 2025.10 says

| Question | Answer | Mark |
|---|---|---|
| May an alias name a token of another file? | The Format module does not say. It describes one file ("Design token files are JSON ... files that adhere to the structure described in this specification", section 4) and never mentions several files, merging or load order. A curly-brace reference "can ONLY target complete tokens" (7.1.1). | `source (fetch)`; 7.1.1 `summary` |
| Can a JSON Pointer `$ref` name a file (`other.json#/color/muted`)? | The Format module's only example is fragment-only (`{"$ref": "#/button"}`, 6.4.1); a file part is not defined there. | `source (fetch)` |
| Where do several files meet? | In the Resolver module. A set "will be merged in array order", and "the last occurrence in the array will be the final value" (4.1.4). A modifier's contexts follow the same rule (4.1.5.1). `resolutionOrder` merges sets and modifiers, "tokens later in the array overriding any tokens that came before them" (4.1.6, 6.2 step 3). | `source (fetch)` |
| When are aliases resolved? | Once, after everything is merged: "Aliases MUST NOT be resolved until this step", "After the ordering has been flattened into a single tokens structure, the only remaining step is resolving aliases" (6.3). So an alias in the project's file that names a token of Signal's file is what the resolver is made for, although no sentence says it in so many words. | `source (fetch)`; the conclusion `reasoned` |
| How is a mode chosen? | An input of strings, `{"theme": "dark"}` (5, 5.2); a modifier may declare a `default` (4.1.5.3). | `source (fetch)` |
| How does a resolver name files? | A reference object, `{"$ref": "path/to/example.json"}`, relative to the resolver document (4.2, Example 10). "Tools MUST support same-document reference objects"; other URI types are the tool's choice (4.2). Bundling (section 7) inlines the files into one document; it is not normative. | `source (fetch)`; 7.2 `summary` |
| Is a clash (one path in two files) an error? | No. The later occurrence wins, silently. | `source (fetch)` |

So the standard's model for "the project's tokens over Signal's" is a resolver document: Signal's file as a set (or as a modifier with contexts `day` and `dark`), the project's file as a later set, aliases resolved against the merge. A single token file with a dangling `{color.surface}` is not invalid by the schema (it cannot check alias targets), but a tool that opens it alone cannot resolve it. `reasoned`

Earlier notes: `dtcg.md` ("The resolver, and what `#embed` allows") already found that the compiler cannot open a file a resolver names, and listed three ways: a bundled document, a file map, inline sources. Decision 8 there chose one file per mode now and the resolver later. This note is the first concrete case for that later step.

## How CppReflectUI reads one document today

- `crui::tokens<Doc, O>` (`include/crui/tokens.hpp`) parses one embedded array: `token_root<Doc>()` is the root object, and every alias is resolved against that root (`follow_alias(root, alias, depth)` walks the dotted path from it, takes `$type` from the groups on the way, follows a chain of at most 8 aliases and names a circle). `source`
- The struct of the tokens is generated from the same document (`token_group_t<Doc, Offset, Inherited>`), and a member's C++ type comes from the resolved type (`token_member_type`: a colour with alpha is `token<rgba_color>`). So the type of a member that is an alias depends on its target. `source`
- `crui::design<D>` holds a typed struct (`design_of<Tokens>{.tokens = tok}`); `crui::look<"tile", D>` reads members of that struct by name. Neither `look.hpp` nor `mode_look.hpp` sees JSON. So references are a matter of `tokens.hpp` alone: once `tok.tile.bg_color` is a resolved value, looks and mode looks work unchanged. `source`, `reasoned`
- Signal's documents are `crui::signal::detail::day_json` and `dark_json` (`include/crui/signal.hpp`), read with their own settings tag `signal_settings`; they are 2.6 KB each. Nothing public names the documents, only the loaded `day_tokens` and `dark_tokens`. `source`
- `tools/check_tokens.py` checks each file alone and resolves aliases inside it: a token whose type comes only from an alias into another file is reported as "untyped token". `tools/editor/token_stubs.py` resolves aliases inside one root too, for the values it writes into the stubs. Both need the list of files a project reads. `source`

## How a reference would be resolved at compile time

- **The documents.** Each file is `#embed`ded by the program, as today: the compiler cannot follow a path written in JSON. A reference therefore needs the referenced document as a template argument: a list `Doc, Ref...` (the project's file and the files it may name). `reasoned`
- **The lookup.** `follow_alias` and `alias_target` take the list instead of one root and walk each in order until the path exists. The `$type` of the groups on the way is taken in the document where the path was found. A chain may cross files (the project names Signal's `color.muted`, which is itself an alias inside Signal's file); the circle check follows the same list. `reasoned`
- **The order on a clash.** The resolver's rule is "later wins", with the project's set after Signal's, so the project's own token beats Signal's at the same path. Lookup in the order "project first, then the references" gives that result without a merge. `reasoned`
- **What the struct holds.** Two choices: only the project's own groups (the references are targets, not members), or the union of all documents (the resolver's flattened structure). The first keeps the struct, the compile cost and the error messages as they are; the second makes `tok.color.surface` reachable through the project's struct, but then a project struct that merges Signal's grows by Signal's 30 tokens and a group in both files has to be merged member by member in reflection. `reasoned`
- **Cost.** Parsing a 2.6 KB document is paid once per document (`token_root` is a variable template per `Doc`). Each alias into it walks the path through `json::value::operator[]`, which scans an object's text. Not measured yet: the plan is a probe with the coffee file's aliases against `day.json`, measured with `tools/compile_report.py` and, if it is a candidate for the nightly, `tools/metrics/probes.json`.
- **Errors.** An alias that no document holds names the path and the documents searched ("the alias {color.surfce} points at nothing in tokens.json or Signal's day tokens; the nearest: color.surface"); the `nearest.hpp` messages can be used as for icons. A clash could also be made an error instead of "project wins" (question 4).
- **Settings.** Each document keeps the settings it is read with today: Signal's files their own tag, the project's file `crui::cfg`. `reasoned`

## With crui::mode_look and Signal's two files

With references, `crui::design<day>` and `crui::design<dark>` are the same project file read against `day.json` and against `dark.json`. `check_pair` then compares two structs made from one file: they have one shape by construction, except where a target's type differs (a colour with alpha in one mode and not in the other gives `token<rgba_color>` against `token<lv_color_t>`), which `check_pair` reports as today. Nothing in `mode_look.hpp` changes. `reasoned`

## Design tools and our checks

- A design tool that opens `tokens.json` alone shows the references unresolved. Tokens Studio and Penpot load several files as sets; Terrazzo reads a resolver document; Figma imports one file per mode (`dtcg.md`, "Tool support"). So the list of files belongs in a form tools read: a resolver document beside the token file is the standard's own. `source` from `dtcg.md`, `reasoned`
- `tools/check_tokens.py` and `tools/editor/token_stubs.py` need the same list. If a resolver document is the source of the list, both read it; otherwise CMake passes the list (as `cppreflectui_editor_support` passes token files today, `cmake/editor.cmake`). `source`, `reasoned`

## API alternatives

**A. A list of documents in C++.** The project names the files it reads, in order:

```cpp
constexpr char tokens_json[] = {
#embed "tokens.json"
    , 0};
constexpr auto day_tok = crui::tokens_over<tokens_json, crui::signal::day_document>;
constexpr auto dark_tok = crui::tokens_over<tokens_json, crui::signal::dark_document>;
template <> inline constexpr crui::design_of<decltype(day_tok)> crui::design<day>{.tokens = day_tok};
template <> inline constexpr crui::design_of<decltype(dark_tok)> crui::design<dark>{.tokens = dark_tok};
template <> inline constexpr crui::mode_designs_of<day, dark> crui::mode_designs<crui::override>{};
```

- `crui::tokens_over<Doc, Ref...>` (a new name, since the second parameter of `crui::tokens` is the settings tag) reads `Doc`'s groups; an alias is looked up in `Doc`, then in each `Ref` in order. `crui::signal::day_document` and `dark_document` become public names for Signal's embedded files.
- Cost: a change in `tokens.hpp` only (the root becomes a list), one new public name and two document names; the editor stubs learn the new name. Compile cost not measured yet.
- Tools: CMake passes the list to `check_tokens.py` and `token_stubs.py`. Design tools see unresolved references unless a resolver document is also written (by hand, or by a tool from the CMake list).

**B. A resolver document, read by the compiler with a file map.** The project's `tokens.resolver.json` is the standard's own: a set for the project's file and a modifier `mode` with contexts `day` and `dark` that name Signal's files. The program embeds the resolver and each file it names, and picks a context:

```cpp
inline constexpr crui::token_files coffee_files{
    crui::token_file<"tokens.json", tokens_json>, crui::signal::day_file, crui::signal::dark_file};
constexpr auto day_tok = crui::resolved_tokens<resolver_json, coffee_files, {{"mode", "day"}}>;
template <> inline constexpr crui::design_of<decltype(day_tok)> crui::design<day>{.tokens = day_tok};
```

- The resolver is the one source of the list for the compiler, the Python checks and design tools that read resolvers (Terrazzo). A path the map lacks, a context that does not exist, an input outside the contexts are compile errors (plan slice 7 of `dtcg.md`).
- Cost: a reader for the resolver's sets, modifiers and `resolutionOrder` in constant evaluation, on top of A's lookup (B uses A inside). More code and a larger first version; the resolver module is stable 2025.10 and read by few tools.

**C. Resolve at build time, compile a generated file.** A tool (`tools/dtcg_bundle.py`) reads the project's file and Signal's, replaces each reference with its value, and writes one file per mode into the build directory, which the program embeds. Nothing in C++ changes.

- Cost: a build step and generated files; a bad reference is an error of the tool, not the compiler (against the owner's rule that a mistake is a compile error with a message); the editor stubs read the generated file.

**Recommendation: A now, B later on top of it.** A is the smallest change that gives the coffee project one file for both modes, keeps every mistake a compile error and leaves looks and mode looks as they are. B is the standard's form for tools and can be added later as another way to name the same list: its sets and modifiers resolve to A's ordered list for one input. C contradicts the compile-error rule.

## Questions for the owner

1. **The form**: A (a list of documents in C++), B (a resolver document read by the compiler with a file map), or C (a build-time tool)? I propose A now and B later.
2. **What the project's struct holds**: only the project's own groups, with the referenced files as targets of aliases only (`tok.tile.bg_color` exists, `tok.color.surface` does not; Signal's tokens stay `crui::signal::day_tokens`), or the union of all files as the resolver flattens them? I propose only the project's own groups.
3. **The order of lookup**: the project's file first, then the references in the order written (the resolver's "later wins" with the project's set last)? I propose yes.
4. **A clash**: when the project's file and a referenced file hold the same path, does the project's token win silently, as the resolver's rule says, or is it a compile error that names both? I propose silent, as the standard does, with `tools/check_tokens.py` listing such clashes as a warning.
5. **Design tools**: should every project that uses references also carry a resolver document beside its token file, so that Terrazzo and other resolver readers open the pair, even while the compiler reads the list from C++ (A)? Or is a token file that a tool opens alone, with unresolved references, acceptable for now?
6. **Signal's files as public names**: may `crui::signal::day_document` and `dark_document` (the embedded arrays) become public, so a project can name them, or should Signal offer them only through a ready list (`crui::signal::documents<mode>`)?
7. **The coffee screens**: is "every look of the coffee machine names Signal's colours by reference, one project file for both modes" the target of step 5, so that the tutorial's text shows `{color.surface}` and the two-line design of each mode?

## Decisions (owner, 2026-11-28)

1. A now: `crui::tokens_over<tokens_json, crui::signal::day_document>`, a reference that no document holds is a compile error with a message. B (a resolver document read with a file map) comes later, on top of A.
2. The project's struct holds only its own groups; Signal's tokens stay `crui::signal::day_tokens` and `dark_tokens`.
3. Lookup as proposed: the project's file wins, as the project's set is last in the resolver's order ("later wins").
4. A clash (one path in the project's file and in a referenced file): the project's token wins silently and `tools/check_tokens.py` warns; an opt-in restriction in the settings file makes it a compile error that names both paths, with its compile-fail test.
5. From the start, a project that uses references carries a standard resolver document beside its token file, in the 2025.10 resolver form, checked against `tools/dtcg/2025.10/resolver.json` by `tools/check_tokens.py`, so that design tools that read resolvers open the pair.
6. `crui::signal::day_document` and `crui::signal::dark_document` become public names (`docs/reference/headers.json`, the editor stubs, the docs).
7. Step 5 of the coffee tutorial: every look of the machine names Signal's colours by reference, one project `tokens.json` for both modes, read once over `day.json` and once over `dark.json` into the two designs of `crui::mode_look`.
