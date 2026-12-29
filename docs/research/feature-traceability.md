# Features and the scenarios that verify them

How a program declares its features and their edge cases in C++, how a scenario says which of them it verifies, what the compiler refuses, and how a person or an agent reads the result. Researched and designed on 2026-12-27. Nothing of it is built.

The owner's question: "Let's make an research how we should do it - it should be used in compile-time so that it used in tests (it will make it live document). User and AI agent should have easy way to check the list of the features and be able to check what and how test/verify them."

Marks follow [README.md](README.md): `source` is a primary source, a file of ours included, that was read (the task's word for it was `read`), `measured` is a run of ours, `summary` is a search engine's text, `recalled` is from memory. `reasoned` is added for a conclusion with no run behind it. Every finding here is of 2026-12-27 unless it says another date. **Every C++ block is a sketch that was not compiled.** "The watch" is `examples/watch` at commit `6f9b21d8`; the board's runner is being extended in this worktree by someone else, and that change is named where it matters.

## The answer in short

1. A feature is a struct of `constexpr` members in one header of the program: its title, what the user gets, its use cases and its edge cases. Reflection reads the names, so no name is written twice.
2. A scenario is a `constexpr` object beside its function's declaration, in one other header. It names the cases it verifies as C++ names, so a wrong or removed case does not compile.
3. One source file sees both headers. There the compiler refuses a case with no scenario, unless the case says why.
4. A small program prints both as one committed file, `features.json`, with a staleness test. CMake reads its test names from that file, and `tools/features.py` answers questions from it.
5. A run's results are a second artefact, with the scenario's name, the place (desk or board), the commit and the date. The declarations say what must be proved; only a run says what was.
6. Both are JSON with a published schema and a version, so that other tools can use them. JUnit XML is the first export, `needs.json` the second. See "Forms that other tools can read".

## Where the watch stands

| Finding | Where | Mark |
|---|---|---|
| There are 87 scenarios in 16 files. Each file has a table of `{name, title, function}` in an anonymous namespace. | `examples/watch/scenarios/*.cpp` | `measured` (counted) |
| The names are written again in CMake: 83 in `set(scenarios ...)` and four in the call of `--listed`. The test `watch_scenarios_listed` compares the two. | `examples/watch/CMakeLists.txt` | `source` |
| Three more places repeat the lists: the 16 functions in `every_scenario()`, the functions in the board's runner, and nine launcher names for the runs at a device's frame time. | `scenarios/main.cpp`, `ports/esp32s3_amoled_175/watch/main/scenarios_main.cpp` | `source` |
| `tools/page_numbers.py` finds the number of scenarios with a regular expression over the CMake list. | `tools/page_numbers.py` | `source` |
| **No line of a run carries a scenario's name.** Both runners start `crui::scenario s{one.title, ...}`, so a log says "A flick of the grid" and never `launcher_flick`. | the two runners | `source` |
| No line says the commit, the place or the date. | `include/crui/scenario.hpp` | `source` |
| A scenario that expects nothing passes: `all_passed` is true for `RESULT x 0 passed 0 failed`. | `tools/scenario_report.py`, run on three lines | `measured` |
| A sentence with a keyword in it is read wrongly: `PASS The wearer reads STEP by step` is taken as a step called "by step". The tool looks for each keyword anywhere in the line, `STEP` before `PASS`. | the same, `keyword_of` | `measured` |
| No scenario is about the dice, the calculator, the breathing or the water; two others pass through the dice and the water. `main.cpp` checks "the small applications". | the 87 names, a search of the scenarios, `docs/watch.md` | `source` |

The scenarios also differ in what they need, and the design has to express each of these or keep it by hand:

| Today | What it is |
|---|---|
| `beyond_a_frame` | `launcher_flick` stays on the desk: it lasts 50 ms, and a frame of the launcher takes 30 to 45 ms on the board |
| `no_contrast`, `no_pixel` | The board has no picture to read, so its stubs return 0. `button_readable` and checks in `map.cpp` and `map_fingers.cpp` read them |
| `settings_set`, `settings_kept`, the two old stores | Two processes share one file, and the order matters |
| `settings_mute_put_off` | The scenario `settings_was_loud`, run a second time over another file |
| The runs with `--frame 30` | The same scenario, run a second way |

At `6f9b21d8` the board runs the two launcher files only. The uncommitted change in this worktree runs every file but the settings.

## Prior art

| Tool | What it makes easy | What goes stale, or is not checked | Source |
|---|---|---|---|
| Gherkin and Cucumber | One text is the document and the test. `Feature` holds `Rule`, "one business rule that should be implemented", which holds scenarios. Tags are inherited, and may name a requirement in another system. A step with no code is reported as undefined. | The link from a sentence to its code is text, matched when the test runs. A tag is any string. A rule with no example is no error in what was read. | [reference](https://cucumber.io/docs/gherkin/reference/), [API](https://cucumber.io/docs/cucumber/api/) `source` |
| Living documentation (BDD) | The aim, in Cucumber's words: "system documentation that is automatically checked against the system's behaviour". | Only what a scenario says is checked. A feature nobody wrote down is not missed. | [BDD](https://cucumber.io/docs/bdd/) `source`; the second half `reasoned` |
| sphinx-needs | Requirements as objects in the documentation, filtered into tables, and exported as `needs.json` with a schema. The project's own checks run as warnings. sphinx-test-reports reads a test run's XML into the same objects. | The document and the test meet through an id typed in both. Coverage is a filter the project writes. | [configuration](https://sphinx-needs.readthedocs.io/en/latest/configuration.html), [builders](https://sphinx-needs.readthedocs.io/en/latest/builders.html), [test-file](https://sphinx-test-reports.readthedocs.io/en/latest/directives/test_file.html) `source`, in parts |
| Doorstop | One file for each requirement, in git. A link keeps a fingerprint of its parent: when the parent changes, the link is "suspect" until a person clears it. An item with no child link is a warning, an unknown id is an error. | Clearing is by hand, and can be done without reading. | [validation](https://github.com/doorstop-dev/doorstop/blob/develop/docs/cli/validation.md), [item](https://github.com/doorstop-dev/doorstop/blob/develop/docs/reference/item.md) `source` |
| OpenFastTrace | An item says which kinds of coverage it needs. A link is covering, outdated, predated, ambiguous, unwanted or orphaned. The id carries a revision. | The revision is raised by hand. | [requirements](https://github.com/itsallcode/openfasttrace/blob/HEAD/doc/spec/system_requirements.md) `source` |
| Allure | A report grouped by epic, feature and story, with steps and attachments. | The three labels are strings on a test, so a misspelled feature is a new feature, and one with no test does not appear. | [pytest](https://allurereport.org/docs/pytest/) `source`; the consequence `reasoned` |
| Catch2, doctest | Tags and suites that select tests. doctest adds `description`, `may_fail` and `should_fail`. | Strings. Nothing knows the full set. | [Catch2](https://github.com/catchorg/Catch2/blob/devel/docs/test-cases-and-sections.md), [doctest](https://github.com/doctest/doctest/blob/master/doc/markdown/testcases.md) `source` |
| GoogleTest | `RecordProperty("key", value)` puts any fact into the XML of the run. | It is known only after the run, and the last value for a key wins. | [advanced](https://github.com/google/googletest/blob/main/docs/advanced.md) `source` |
| Robot Framework | Tags such as `requirement: 42` on a test or a whole file. | Free text again. | [user guide](https://github.com/robotframework/robotframework/blob/master/doc/userguide/src/CreatingTestData/CreatingTestCases.rst) `source` |
| Rust | `#[test]` on a function is the registration: no list is kept beside it. | It carries no feature. | [reference](https://github.com/rust-lang/reference/blob/master/src/attributes/testing.md) `source` |
| NASA SWE-052 | Traces must go both ways: every requirement to its verification, and nothing built without a requirement. | The handbook itself says that a matrix kept by hand needs updates at every change and a person who owns it. | [SWE-052](https://swehb.nasa.gov/display/SWEHBVD/SWE-052+-+Bidirectional+Traceability) `source` |
| DO-178C, ISO 26262 | Both ask for traces between requirements, code, tests and results. | The standards were not read. [AC 20-115D](https://www.faa.gov/documentLibrary/media/Advisory_Circular/AC_20-115D.pdf), which was, only recognises DO-178C and says nothing on tracing. | `recalled`, and for ISO 26262 `summary` ([Parasoft](https://parasoft.com/learning-center/iso-26262/requirements-traceability)) |

What to take from them:

- **The link is where every tool goes stale**, because it is a string in two places. Here it can be a C++ name, which the compiler checks. None of the tools above does that, as far as their pages were read. `reasoned`
- Take from OpenFastTrace that the feature says which kind of proof it needs, and from Doorstop that a proof has a state between good and missing: it was good for an older version.
- Take from Rust that a declaration is the registration.
- A list of features cannot see the feature that nobody listed. Something of the program itself has to be compared with the list: see "Is the list itself complete".

## What C++26 in GCC 16.2 allows

| Question | Finding | Mark |
|---|---|---|
| Is P3394 in GCC 16? | Yes, with `-std=c++26 -freflection`, beside reflection, `define_static_string` and `template for`. | [GCC 16 changes](https://gcc.gnu.org/gcc-16/changes.html) `source` |
| What can be annotated? | A type, a type alias, a variable, a function, a namespace, an enumerator, a base class and a data member. | [P3394R4](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3394r4.html) `source` |
| Does GCC read them all? | Its tests read annotations of functions, variables, namespaces, classes and members with `annotations_of`. For an enumerator and an enum, the tests that were read only place an annotation; none reads it back. | [annotations3.C, annotations1.C](https://github.com/gcc-mirror/gcc/tree/releases/gcc-16/gcc/testsuite/g%2B%2B.dg/reflect) `source` |
| Where does it stand? | On an enumerator after the name: `flick [[=...]]`. On an enum or a struct after the keyword: `enum class [[=...]] launcher`. On a function first in the line. An attribute and an annotation do not share one pair of brackets. | annotations1.C, annotations2.C `source` |
| What may it hold? | A value of a structural type that can be copied. A text is a character array: GCC 16.2 refuses `std::string_view`. | annotations4.C, annotations7.C `source`; `less-boilerplate.md` `measured` |
| Can it name a function? | Yes: a function pointer as an annotation, read back and called. | annotations18.C `source` |
| Are later declarations seen? | They add up: `annotations_of` gives what stands before the point of the question. A question asked too early gives a shorter answer, with no error. | annotations6.C `source` |
| Can the members of a namespace be listed? | Yes, and a function declared twice is listed once. The repository has done it for one namespace and spliced a member it found. | members_of2.C `source`; `less-boilerplate.md` `measured` |

How the repository uses annotations today: `crui::described` on the members of `crui::config` (`include/crui/config.hpp`), read in `tools/reference/settings.cpp` by a `template for` over `annotations_of(Member)` and `std::meta::extract`; and `crui::caption` on the members of a row type (`include/crui/repeat.hpp`), read by `caption_of`, which looks for an annotation whose type is a `caption<N>`. Both hold a `char[N]`. `source`

Four limits shape the design:

1. **Reflection sees one source file and what it includes.** A table in an anonymous namespace of `launcher.cpp` cannot be read from another file. So "no scenario verifies this case" is a compile error only in a file that includes the declaration of every scenario. Without such a header it can only be a test.
2. **Clang reads no annotation**, so clangd marks each one, and `tests/editor` skips a file that has them (`examples/repeat/main.cpp`). An annotation in a header that all scenario files include would take all of them out of the editor check.
3. **A scan costs compile time where it is instantiated.** The rules of `CLAUDE.md` hold: a header of its own, the scan behind a template parameter, and the program's namespace as that parameter, never `^^::`.
4. **CMake configures before anything is compiled**, and a program built for the board does not run on the desk. So CMake reads the list from a file that is there already.

## The design

### Declare the features

One header of the program. A new opt-in header `crui/features.hpp` brings the types. It is no part of the application: only the scenarios include it.

```cpp
// examples/watch/features.hpp                                   sketch, not compiled
namespace watch::features {

struct launcher {
  static constexpr crui::feature about{
      .title = "The launcher",
      .tells = "Fourteen applications on a grid. The one at the centre opens.",
  };
  static constexpr crui::use_case pull{.says = "A pull of the grid brings the next application to the centre"};
  static constexpr crui::use_case flick{.says = "A flick carries the grid two applications on"};
  static constexpr crui::use_case open{.says = "A press on the bezel opens the one at the centre"};
  static constexpr crui::edge_case resting_finger{.says = "A finger that rests on the grid moves nothing"};
  static constexpr crui::edge_case from_the_edge{.says = "A drag that starts at the edge does not move the grid"};
};

struct alarm {
  static constexpr crui::feature about{.title = "The alarm", .tells = "..."};
  static constexpr crui::use_case heard{
      .says  = "The wearer hears the alarm",
      .proof = crui::by_hand{.how = "Set the alarm a minute ahead and listen", .needs = {.sound = true}},
  };
};

}  // namespace watch::features
```

- **The id is the C++ name**: `launcher.resting_finger`. Reflection reads it, and nobody types it as a string.
- **A struct, not a namespace, for one feature.** A namespace can be opened again in a header that the check does not include, and the check would then miss a case without a word. A struct is closed.
- **The namespaces themselves can still be opened again**, so there is one rule: all features in one header, all scenarios in one other. A tool can check that by searching the program's files for the two namespaces.
- **`use_case` and `edge_case` are two types**, so the reports can count edge cases apart. That is what the owner asks about most.
- **No annotation is needed.** The texts are ordinary members, so clangd completes them, and a text is a `const char*` and no array type of its own.

### Say what a proof needs

There are two different questions, and today's exceptions come from mixing them.

| Question | Asked of | Values |
|---|---|---|
| What is enough proof? | The case | `.proof`: on the desk and on the board (the default), `crui::on_desk<"why">`, `crui::on_board<"why">`, `crui::by_hand{...}`, or `crui::unverified<"why">` |
| What must be there? | The case by hand, and the scenario | `.needs`: `sound`, `network`, `phone`, `card`, `hand`; for a scenario also `screen_pixels` and `kept_settings` |

A runner says what it has. A scenario that needs more is not run, and says so (`SKIPPED`, below). That replaces the stubs that return 0: a check that reads a stub proves nothing, and may even hold.

A case that only a person can prove, such as a sound or the feel of a real finger, is in the same list and the same report. Its `.how` is the instruction, so `tools/features.py` can print the check sheet for a release.

### Say what a scenario verifies

The scenarios of the program are declared in one header, which the runners and the scenario files include. An object stands beside each function's declaration, and its name is the name of the test.

```cpp
// examples/watch/scenarios/journeys.hpp                         sketch, not compiled
namespace watch::journeys {

crui::task<> a_pull(crui::scenario&, stage);
inline constexpr crui::journey launcher_pull{
    .title    = "A pull of the grid",
    .run      = &a_pull,
    .verifies = crui::cases<features::launcher::pull, features::launcher::from_the_edge>,
};

crui::task<> a_flick(crui::scenario&, stage);
inline constexpr crui::journey launcher_flick{
    .title    = "A flick of the grid",
    .run      = &a_flick,
    .verifies = crui::cases<features::launcher::flick>,
    .place    = crui::on_desk<"The flick lasts 50 ms; a frame of the launcher takes 30 to 45 ms on the board">,
};

}  // namespace watch::journeys
```

`crui::cases<...>` takes the cases as template arguments, by reference. The check then compares reflections of objects (`std::meta::reflect_object`), not addresses: under a sanitizer GCC 16.2 does not compare every address in a constant expression (`CLAUDE.md`). Whether this holds in every preset is the first thing to try. The type of `.verifies` is open too: the check needs reflections or types, and an object that a runner reads at run time cannot hold a `std::meta::info`. `reasoned`

A scenario claims a case as a whole. Marking the single expectation that proves it would be finer, but needs a line and a call for each case. Start with the claim, and look at the claims in review.

The functions move out of the anonymous namespaces. A function that nobody declared in the header would then be silent, where today GCC warns of an unused one. `-Wmissing-declarations` on the scenarios' target brings the warning back. `reasoned`

### What the compiler refuses

One source file includes both headers and holds one line: `static_assert(crui::every_case_is_verified<^^watch::features, ^^watch::journeys>());`. The runner is a good place for it.

| Mistake | When it is found | Kind |
|---|---|---|
| A scenario names a case that does not exist, or no longer does | Compiling any file with the header | The compiler's own error |
| A scenario names no case | the same | Error: `crui::cases<>` is refused, and leaving `.verifies` out must be made an error too. A member with no default is only a warning, so it needs `-Werror` or a type that cannot be made from nothing |
| A scenario names one case twice | the same | Error |
| Two cases of one name in a feature | the same | The compiler's own error |
| A case with no scenario | The one file | **Error, unless the case says `crui::unverified<"why">`** |
| `unverified` on a case that has a scenario | The one file | Error: the excuse is out of date |
| A case by hand that a scenario claims | The one file | Error: one of the two is wrong |
| Every scenario of a case stays on the desk, and the case wants the board | The one file | Error, unless the case says `crui::on_desk<"why">` |
| Two cases with the same sentence, or two scenarios with one title | The one file | Error: a report could not tell them apart |
| A feature with no case | The one file | Error |
| A feature with no edge case | Report | A line. As an error it would bring invented edge cases |
| Two scenarios for one case | Nowhere | That is good |
| `features.json` is out of date | A ctest | Fails |
| A case whose proof is missing, failed or older than the code | Report, and a gate for a release | A run is needed to know it |
| A scenario that ran and expected nothing | `scenario_report.py --check` | Fails, unless it said `SKIPPED`. It passes today |
| A function in the scenarios' header with no object beside it | The one file | Error: each function of that namespace is the `.run` of exactly one object |

The rule behind the errors is the owner's of 2026-12-23 ([app-rules.md](app-rules.md), decision 2): what cannot be judged is an error until the code says something about it. `crui::unverified<"why">` is the sibling of `crui::contrast_unchecked<"why">`, and every reason is printed in the report.

A message names all of them at once and says what to write:

```text
crui: no scenario verifies these cases: launcher.resting_finger, launcher.from_the_edge. Name each in the
.verifies of a crui::journey, or say why it has none: .proof = crui::unverified<"why">.
```

### Is the list itself complete

The compiler cannot know a feature that nobody wrote down. It does know the program's screens. If a feature names the screens it is about, the same check can refuse a screen that no feature names:

```cpp
.screens = crui::screens<screen::applications>,                  // sketch, not compiled
static_assert(crui::every_screen_has_a_feature<watch::screen, ^^watch::features>());
```

The watch has 22 values in `enum class screen`. The same idea fits what the settings keep and the tiles of the quick settings. This is the only check here that finds something nobody thought of, so it is worth more than its size.

### The list as data

A program made by a CMake function prints the declarations as JSON, as `tools/reference/headers.cpp` does for `headers.json`. Reflection only makes the arrays; the text is put together at run time. That keeps the JSON out of constant evaluation, where `headers.cpp` needs a limit of 250 million operations.

```json
{
  "$schema": "https://raw.githubusercontent.com/CppReflectUI/CppReflectUI/main/docs/reference/features.schema.json",
  "format": "cppreflectui.features", "version": 1,
  "features": [
    {"id": "launcher", "title": "The launcher", "tells": "Fourteen applications ...", "screens": ["applications"],
     "cases": [
       {"id": "launcher.from_the_edge", "kind": "edge", "says": "A drag that starts at the edge does not move the grid",
        "proof": {"desk": true, "board": true}, "scenarios": ["launcher_pull"]}
     ]}
  ],
  "scenarios": [
    {"name": "launcher_flick", "title": "A flick of the grid", "file": "launcher.cpp", "verifies": ["launcher.flick"],
     "board": false, "why": "The flick lasts 50 ms; ...", "needs": []}
  ]
}
```

- It is committed beside the program, `examples/watch/features.json`, and a test fails when it differs, as `headers_data` does.
- It holds no result, date or commit: those change with every run, and the file would never be current.
- A scenario's `file` cannot be read from its declaration in the header. Either the tool finds the function's definition, or the field goes.

**CMake reads the same file** (`file(READ)` and `string(JSON ...)`), so the lists in `CMakeLists.txt` go:

```cmake
# sketch
cppreflectui_scenarios(watch_scenarios DATA features.json FEATURES watch::features JOURNEYS watch::journeys)
```

It adds one test for each scenario, one more at a device's frame time for each that the board runs, and the staleness test. The file is a configure dependency, so a changed list configures again. Someone who adds a scenario builds, sees the staleness test fail, runs the target that writes the file, and has the new test.

| Today's list | What becomes of it |
|---|---|
| The 16 tables and the functions that return them | The objects of the header; a runner walks them by reflection |
| `set(scenarios ...)`, `--listed`, `watch_scenarios_listed` | Go. `features.json` and its staleness test |
| The functions listed in the board's runner, and `beyond_a_frame` | Go. The board runs every object whose `.place` allows it and whose `.needs` it has |
| The nine names at a device's frame time | The scenarios that the board runs. `launcher_flick` drops out of that set, or is named beside it |
| The regular expression in `tools/page_numbers.py` | Reads `features.json` |
| The restart and the old stores | **Stay in CMake by hand.** Their order and their files are facts of the test run, not of the feature. `.needs = {.kept_settings = true}` tells the function to leave them out, and a test checks that each has a run |

The other way is to run the program after each build and let it write the tests, as `gtest_discover_tests` does. It needs no committed file. But then an agent cannot read the list without a build, and a change of the features does not show in a pull request. `reasoned`

### What a run says

New lines of the protocol. A reader of today skips a line whose keyword it does not know (`keyword_of`, `source`), so older tools read the rest. They would take a skipped scenario for one that passed with nothing expected, so the tool changes in the same pull request as the line.

| Line | Said by | Why |
|---|---|---|
| `RUN <commit> <place>` | The runner, once | A run belongs to a commit and a place: `RUN 6f9b21d8 esp32s3_amoled_175`. A `+` after the commit means changed files |
| `WAY <words>` | The runner, once, when it is not the plain run | One scenario runs up to three ways on the desk: plain, at a device's frame time, and over another file of settings |
| `VERIFIED-BY <name>` | The scenario, after `SCENARIO` | The join to `features.json`. The title stays for people |
| `SKIPPED <reason>` | The runner, in place of steps, followed by a `RESULT` of 0 and 0 | "Not run here" must differ from "passed" and from "forgotten" |
| `SCREEN <name>` | The scenario | A picture. [e2e-tests.md](e2e-tests.md), section (e), already plans it |

- **The image has to say its own commit.** The desk knows its checkout, but the board may run an image from yesterday. The build writes the commit into the test image. It must do so at each build, not when CMake configures.
- The cases a scenario verifies are not said: the tool takes them from `features.json` of that commit (`git show <commit>:examples/watch/features.json`). So a line never comes near the limit of 160 characters.
- **`keyword_of` must take the first keyword in the line, as a whole word**, not the first of its own list anywhere. The defect above is there today. The watch's own words are in capitals and a console puts prefixes before a line, so a new keyword is a long word that no screen shows; the names in this table are proposals.
- Each new line changes `scenario.hpp`, `scenario_report.py`, its test, `docs/scenarios.md`, `tests/scenario.cpp` and the editor stub together.

### What was proved, when and at which commit

A run is one document, `run.json`, written by `scenario_report.py --json <file>`. It holds the commit, the place, the date and, for each scenario and way it ran, the verdict and the steps. Its form is under "Forms that other tools can read". The record that is kept as evidence is the same document without the steps.

`tools/features.py` joins the declarations and the records. A case then has one of these states for the desk and one for the board:

| State | Meaning |
|---|---|
| proved | Every scenario that claims it passed there, in every way it runs, and nothing but records has changed since |
| proved before | They passed, and the program or the library has changed since. It says how many commits |
| failed | One of them failed |
| not run | It should run there and has no record |
| left out | The code says why: `on_desk`, `unverified` |
| cannot run there | The place lacks what the scenario needs, such as the pixels of the screen on the board today. It is a gap, not an excuse: it holds up a release until the board has it or the case says `on_desk` |
| by hand | A person said so, on a date and at a commit; or nobody has yet |

"Changed since" is asked of git: any change under the program, its port, `include/crui` or `src`. The records are left out of that question: committing one makes a new commit, and would otherwise end every proof at once. A run with changed files is never a proof. The rule is too careful, as a new comment makes a proof old. A finer rule needs the files of each feature. Start careful.

A record of a check by hand holds no name of the person.

### How a person and an agent ask

```text
python3 tools/features.py list                  every feature: cases, edge cases, proved on the desk and on the board
python3 tools/features.py show launcher         its cases, the scenarios of each, the command that runs each, the last results
python3 tools/features.py missing --board       what still has to be proved on the board, by hand last
python3 tools/features.py report --html f.html  the matrix, the reasons, the steps of each scenario
python3 tools/features.py list --json           the same for a tool
```

`show` ends each case with **how** to verify it: `ctest --preset host-v96 -R '^watch_scenario_launcher_pull$'`, the board's command, or the instruction of the check by hand. That answers the owner's "what and how". For an agent the commands get one line in the program's `AGENTS.md` block, because a file that nothing points to is not found ([agent-docs.md](agent-docs.md)). An MCP tool can come later over the same JSON.

### The manual

A chapter is a feature, in the order of the header: `.title`, `.tells`, then one scenario told as instructions. A scenario is marked for it with `.manual = true`, one for each feature. The chapter takes its `STEP` sentences, which already are instructions ("Pull the grid down and to the left"), the `PASS` sentence after a step as what the reader sees, and the picture of each `SCREEN` line.

- **Do not take every scenario.** Many sentences are written for a tester: "Move a finger to the side at the top edge, which is no part of the grid".
- The manual is written from a run that passed. A step that no longer works then has no page, and that is what makes it a living document.
- `s.screen("launcher")` says the line; the runner writes the picture, as `write_the_tiles` is the platform's part today. The pictures come from the desk. `crui::encode_png` takes about 870 KB of LVGL's heap, more than the board's pool ([e2e-tests.md](e2e-tests.md)).
- The watch's pictures are written by `main.cpp` today, not by scenarios. They move one feature at a time.

### What else a change of the library brings

`crui/features.hpp` is opt-in like `scenario.hpp` and included one by one. It needs its stub, uses in `tests/editor/api_uses.cpp`, an entry in `tools/mutation_tests.json`, a compile-fail test for each message above, a page under `docs/`, and the line on the status page. The application does not include it, so it costs a program's own files and its firmware nothing. `reasoned`

## Alternatives

| | A. Plain `constexpr` objects in C++ (recommended) | B. Enums and functions with annotations | C. A JSON file that the program owns |
|---|---|---|---|
| A feature | A struct with members | `enum class [[=crui::feature{...}]] launcher { pull [[=crui::use_case{"..."}]], ... }` | An entry in the file |
| A scenario | An object beside the function's declaration | `[[=crui::journey{"A pull of the grid"}, =crui::verifies<launcher::pull>]] crui::task<> launcher_pull(...);` | Names the case as a string, which the compiler looks up in the embedded file |
| Written for each scenario | A declaration and an object | One declaration: the shortest | An entry in one of the two |
| A wrong case | The compiler's own error; the editor completes the name | the same | A message of ours; the editor completes nothing |
| clangd | Reads it all | Marks each annotation; every file that includes the header leaves the editor check | Reads the code, knows no case |
| Someone who writes no C++ | Reads the JSON and the report, cannot edit | the same | Can edit it |
| A tool without a build | Reads the committed `features.json` | the same | Reads the source itself |
| Risk | Comparing objects under the sanitizers, not tried | Reading an annotation of an enumerator, not found in GCC's tests | Two sources: the file and the code. The compiler must parse it |

**Both, JSON for the texts and C++ for the links**, was considered. It splits a case into two places again, which is the fault of every tool above. The committed JSON of alternative A gives its reader the same file, written by the compiler.

**Recommendation: A.** B is shorter and shows more of C++26, but it breaks the editor exactly where people and agents write features. A still rests on reflection: the names, the walk, the check and the JSON all come from it. When Clang reads annotations, B can be offered as a second spelling over the same check.

## Forms that other tools can read

The owner's addition of 2026-12-27: "One thing we should support is making reports, lists, etc. In a way that other tools/solutions can reuse (eg. By using json files, or maybe something else - make research)."

**Recommendation.** Two JSON documents of our own are the source, each with a published JSON Schema and a version: `features.json` (what is declared) and `run.json` (what one run did). Everything else is written from them. Export JUnit XML first, `needs.json` second and Allure's result files third, when someone asks. Leave out the rest, for the reasons below.

No existing form holds all of ours. The forms for tests know no feature without a test, and the forms for requirements know no steps, pictures or numbers. So one of them as the source would lose something at the first step. `reasoned`

### What each form can carry

"Whole" means in a field that the form has for it. "As text" means that a reader shows it and does not understand it. The cells come from the pages linked in the next table (`source`; for SARIF from the standard's table of contents only), with these exceptions: the row of ReqIF is `recalled`, and the first and the last row are our own design (`reasoned`).

| Form | Steps as sentences | Pictures | Measurements | Desk or board | Commit and date | Feature and edge case | A case with no scenario |
|---|---|---|---|---|---|---|---|
| JUnit XML, written by us | As text, or as `step` properties, a convention | A path, by convention | A property | In the class name | A property, and the time stamp | A property, or the class name | Only as a made-up skipped test |
| JUnit XML from `ctest` | As text, cut at 1024 bytes | No | **No**, see below | No | The date only | Labels, joined in one property | No |
| TAP 14 | Subtests | In the YAML block, as text | the same | the same | the same | the same | `# TODO`, near enough |
| Cucumber Messages | Whole | Whole, embedded or by link | An attachment | As text | Whole | A tag on a Gherkin feature | No |
| Cucumber JSON | The older form of the same, with no schema to say what it holds | the same | the same | the same | the same | the same | No |
| Allure results | Whole, nested | Whole, for each step | A parameter | A label or a parameter | Commit in the environment file, as text; date whole | Whole: `epic`, `feature`, `story` | No |
| Open Test Reporting | As nested tests | A file with its media type | Key and value | Key and value | Whole, by its Git extension, with "clean" or not | A tag | No |
| CTRF | Whole: a name and a status | Whole, for each test | Under `extra` | `testEnvironment` | Whole | `tags`, `labels` | No |
| SARIF | No | An attachment | A property bag | A property bag | Whole | As the rule | Whole: a finding with a place in the code |
| ReqIF | No | An object in a text | No | No | No | Whole, with links | Whole |
| `needs.json` | No | No | No | A field that the project declares | the same | Whole, with links both ways | Whole |
| Our two documents | Whole | A path | Whole | Whole | Whole | Whole | Whole, with its reason |

### Who reads it, its terms, and what writing it needs

| Form | Who reads it | Specification and licence | New dependency to write it | Mark |
|---|---|---|---|---|
| JUnit XML | GitLab's test reports, Jenkins and most CI systems. GitHub shows none by itself: the search found only third-party actions | **No official specification.** [testmoapp/junitxml](https://github.com/testmoapp/junitxml) writes down what is common; [GitLab](https://docs.gitlab.com/ci/testing/unit_test_reports/) lists what it reads | None: `xml.etree` | `source`; GitHub `summary` |
| `ctest --output-junit` | the same | [CMake](https://cmake.org/cmake/help/latest/manual/ctest.1.html), since 3.21 | None | `source`, `measured` |
| TAP 14 | TAP harnesses | [testanything.org](https://testanything.org/tap-version-14-specification.html) | None: lines of text | `source` |
| Cucumber JSON | Older Cucumber reporters | No formal schema, and in maintenance mode: Messages is "the preferred standard" ([messages](https://github.com/cucumber/messages)) | None | `source` |
| Cucumber Messages | Cucumber's HTML formatter and the reporters built on it | JSON Schema, one message on a line, [MIT](https://github.com/cucumber/messages/blob/main/LICENSE) | None | `source` |
| Allure results | Allure Report and Allure TestOps | [The result file](https://allurereport.org/docs/how-it-works-test-result-file/); the tool is [Apache-2.0](https://github.com/allure-framework/allure2/blob/main/LICENSE) | None to write. A reader installs Allure | `source` |
| Open Test Reporting | Allure Report 3 and Jenkins' JUnit plugin, by its own list. GitLab has an [open request](https://gitlab.com/gitlab-org/gitlab/-/issues/545747) to read it | XML schemas 0.2.0, [Apache-2.0](https://github.com/ota4j-team/open-test-reporting) | None: `xml.etree` | `source` |
| CTRF | Its own tools and actions | [JSON Schema](https://github.com/ctrf-io/ctrf), MIT, "pre-1.0" by its own words | None | `source` |
| SARIF 2.1.0 | GitHub code scanning | [OASIS](https://docs.oasis-open.org/sarif/sarif/v2.1.0/sarif-v2.1.0.html): "a standard format for the output of static analysis tools" | None | `source` |
| ReqIF 1.2 | Requirements tools; which ones was not confirmed | [OMG](https://www.omg.org/spec/ReqIF), XML. The site refused the page, so the standard was not read | `xml.etree` would do; the Python package `reqif` is a download | `summary` |
| `needs.json` | sphinx-needs, by [`needimport`](https://sphinx-needs.readthedocs.io/en/latest/directives/needimport.html), from a file or an address | [The builder's page](https://sphinx-needs.readthedocs.io/en/latest/builders.html): the file carries its own JSON Schema; the tool is MIT | None | `source` |
| JSON with our schema | Any language, `jq`, an agent, an editor that knows JSON Schema | [Draft 2020-12](https://json-schema.org/draft/2020-12), as `docs/reference/cppreflectui-settings.schema.json` uses today | None to write. To check it, `jsonschema`, which the CI image has already for the token files | `source` |

### Can our results ride on CTest's own JUnit file

Partly. A toy project with no compiler, CTest 4.4.3, 2026-12-27, `measured`:

- The output of a test arrives in `system-out`, with our `STEP` and `PASS` lines. **The output of a passed test is cut at 1024 bytes**; `--test-output-size-passed` raises that.
- The labels of a test arrive as one property: `cmake_labels` with the value `launcher;launcher.pull`.
- **What CTest calls a measurement is lost.** A `<CTestMeasurement>` or `<CTestMeasurementFile>` tag in the output is taken out of the text and is not in the JUnit file. Those reach only a CDash server.
- A test skipped by `SKIP_REGULAR_EXPRESSION` is `<skipped>`, with that name as the message. Our reason is in the text only.
- There is no commit and no place, and a board run is no ctest.

So `ctest --output-junit` is the cheap answer for **all the other tests** of the repository: one option in `ci.yml`. The scenarios get a file from our tool, which also covers the board. The labels are worth having for themselves: `ctest -L launcher` then runs what verifies the launcher.

### The two documents

`features.json` is the file described above, with a head. `run.json` is written by `tools/scenario_report.py --json <file>`, from the desk and from the board alike:

```json
{
  "$schema": "https://raw.githubusercontent.com/CppReflectUI/CppReflectUI/main/docs/reference/run.schema.json",
  "format": "cppreflectui.run", "version": 1,
  "commit": "6f9b21d8", "changed_files": false, "place": "esp32s3_amoled_175", "started": "2026-12-27T10:08:55Z", "lvgl": "v9.6.1",
  "scenarios": [
    {"name": "launcher_pull", "title": "A pull of the grid", "way": "", "verdict": "passed", "held": 5, "failed": 0,
     "verifies": ["launcher.pull", "launcher.from_the_edge"],
     "steps": [
       {"says": "Pull the grid to the right",
        "seen": [{"kind": "expected", "says": "ALERTS, on the left, is at the centre", "held": true},
                 {"kind": "measured", "name": "delay", "value": 12, "unit": "ms"},
                 {"kind": "picture", "name": "launcher", "file": "pictures/launcher.png"}]}
     ]}
  ]
}
```

- **The committed board evidence is the same document without `steps`**, which the schema makes optional. So there is one form for a run and no third one for a record. As a place's file then mixes runs, `commit`, `changed_files`, `started` and `lvgl` may stand on a scenario too, where they beat the document's.
- **A run may be partial, and the evidence is a set of runs.** Someone runs one scenario on the board, and the proof of the others must stay. `tools/features.py` reads every document of the evidence and takes the newest entry for each scenario, place and way, each with the commit of its own run. The desk and the board are separate documents.
- **On the desk each scenario is a ctest of its own**, and tests share no file. So each test writes its own output, `<scenario>.<way>.log` in the build directory, and the tool makes one document of them afterwards. The commit and the place are in the `RUN` line of each; logs of different commits are refused.
- `verifies` is copied into the run by the tool, from `features.json` at the run's commit. A reader of the run then needs no second file, and an old run keeps what was true then.
- **The trace is not a file of its own.** `features.json` has it from the case to its scenarios and from the scenario to its cases. `tools/features.py list --json` prints the two documents joined, with the state of each case.
- **The manual's structure** is a list of chapters: the feature, the scenario, its steps and its pictures. No standard form for it was looked for. `tools/features.py manual --json` prints it, and the Markdown pages are written from it, as the other pages of `docs/` are read by any tool.
- **Versions.** A new optional member keeps the version, and a reader skips what it does not know. A member that goes or changes its meaning raises it. So the published schema does not forbid unknown members; our own test may be stricter, to find a misspelled one.
- The schemas lie in `docs/reference/`, beside the settings' schema. A test checks every committed document and one fresh run against them.
- No host name, user name or serial port goes into a document. The repository is public, and Open Test Reporting warns of the same for Git data.

### The exports, in the order to build them

1. **The two documents and their schemas**, with the first slice. They cost little more than the files the slice needs anyway, and a form is hard to change once others read it.
2. **JUnit XML**, `scenario_report.py --junit <file>`, right after. It has the most readers. `classname` is the place and the first feature (`desk.launcher`), `name` is the scenario and its way. GitLab ignores `properties`, so the steps go into `system-out` as text. It takes only the first of two equal tests and asks for unique names and classes; its page does not say that the suite counts, so the place is not left to the suite. Pictures are `[[ATTACHMENT|path]]` lines there, which GitLab shows. In the same change, `ci.yml` keeps `ctest --output-junit` as an artifact. The page of the job stays our Markdown, because GitHub reads no JUnit and a third-party action is a new dependency.
3. **`needs.json`**, `features.py export --needs <file>`. It is the only form here that takes features, edge cases, scenarios and their links in both directions, for a project that keeps its requirements in sphinx-needs. A project's rule for ids may refuse `launcher.pull`: the default, `^[A-Z0-9_]{5,}`, does (`source`, its [configuration page](https://sphinx-needs.readthedocs.io/en/latest/configuration.html)), so the export writes `CASE_LAUNCHER_PULL` (the prefix also makes a short name such as `map` long enough) and keeps ours in a field. Build it when the watch's features are all declared.
4. **Allure results**, when someone wants to browse runs in a ready tool. It is the closest to ours: feature and story, nested steps, a picture for each step. Until then our own HTML page does it without an installation.

### What to leave out

| Form | Why |
|---|---|
| Open Test Reporting | The best designed of the test forms for us, with the commit, files and reasons. But few tools read it, and those also read JUnit or Allure. Look again when GitLab reads it: it could then take the place of JUnit |
| CTRF | Close to our `run.json`, with a schema and steps. Not as our source: a step holds a name and a status, so expectations, numbers and pictures would sit under `extra`, and it is not at 1.0. An export is a small job if someone asks |
| Cucumber Messages | A test case there needs a "pickle" and step definitions, made from a Gherkin text. We have no such text and would have to invent one |
| Cucumber JSON | No schema, and in maintenance mode |
| SARIF | Its results are findings in code. A scenario is none. The one fitting use is a case with no proof, shown at its line in `features.hpp`, but GitHub would list it among security alerts |
| TAP | It carries less than JUnit, and the readers that matter here read JUnit |
| ReqIF | A large XML form for exchange between companies. Nobody has asked. If a customer does, start from `needs.json` or `features.json` |

## Questions for the owner

| # | Question | Options | Recommendation |
|---|---|---|---|
| 1 | Is a case with no scenario an error? | (a) An error until the code says why. (b) A line in the report. (c) An error for a release only. | (a). It is your rule of 2026-12-23. The small applications then start with `unverified<"main.cpp checks it">`, and the report shows how many are left |
| 2 | Must every case be proved on the board? | (a) Yes, unless the case says why not. (b) Only the cases that say so. | (a). You asked for proof on the board for every feature, and (b) forgets in silence |
| 3 | Where do the results of a board run live? On 2026-12-15 you decided that nothing is published, and the board is on your desk. | (a) Committed files, one for each place, in which a run replaces only the scenarios it ran. (b) A branch of its own, as `metrics` is. (c) Only on your machine. | (a). An agent reads it with no network, a pull request shows it, and git keeps the history. The repository is public, so (a) and (b) both publish the results |
| 4 | When does an old proof count? | (a) Any change of the program or the library makes it "proved before", and a release needs every case proved, with nothing but records changed since. (b) A proof holds for a number of days. | (a) |
| 5 | Is a screen that no feature names an error? | (a) Yes. (b) A line in the report. | (a), as a second check that a program asks for with a line of its own |
| 6 | Who may say that a check by hand passed? | (a) Only you. (b) An agent too, with a picture or a recording as evidence. | (a) for sound and touch. An agent that cannot hear should not sign for a sound |
| 7 | Is the manual for the wearer, in what language, and does it show edge cases? | (a) English, one marked scenario for each feature. (b) Edge cases too, as "good to know". | (a) first |
| 8 | Which exports do you want, beside our own JSON? | (a) JUnit XML now, `needs.json` when the watch is declared, Allure on request. (b) JUnit XML only. (c) All three now. | (a). Each export is a promise to keep, and only JUnit has readers everywhere |
| 9 | Are the two forms a promise to others from their first version? | (a) Yes: version 1, and a change that breaks a reader raises it. (b) "Experimental" until the watch uses all of it. | (b), and it says so on its page: one feature is too little to fix a form on |

## The smallest slice to build first

**The launcher, from the declaration to the answer.** It has nine scenarios in two files. Eight of them ran on the board on 2026-12-27 (commit `47bb9eb5`, `source`), and the ninth, `launcher_flick`, is a real exception.

1. **A probe, before any design is fixed** (an hour or two): one struct with three cases, two objects in a namespace, `crui::cases` by reference. Does the check compile, and does it find a missing case and a missing `.verifies`, under `host-v96`, `host-v10` and `host-v96-asan`? Does Clang read the header with a stub? What does the check cost in instructions? If comparing objects fails under a sanitizer, the cases become the enumerators of an `enum class` for each feature with a table of texts beside it: a value compares everywhere, and Clang reads it.
2. `crui/features.hpp` with `feature`, `use_case`, `edge_case`, `journey`, `cases`, `on_desk`, `unverified` and the one check, with its compile-fail tests.
3. The watch's launcher declared, its nine scenarios moved to the header. The other files keep their tables meanwhile: both runners walk both.
4. The program that prints `features.json`, and its staleness test. CMake reads the launcher's names from it.
5. The lines `RUN`, `WAY`, `VERIFIED-BY` and `SKIPPED`, the repair of `keyword_of`, and the failure of a scenario that expected nothing.
6. `run.json`, and the schemas of both documents with a test. Then `tools/features.py list` and `show`, with the results of a desk run and of one board run.

It is done when `tools/features.py show launcher` names every case of the launcher, the command for each, and its state on the desk and on the board with the commit; and when a new edge case without a scenario stops the build.

After it, in this order: the export to JUnit XML, the other features of the watch and the export to `needs.json`, the check of the screens, the checks by hand, the report as a page, the pictures and the manual, the skill and the definition of done.

## Not verified

- No sketch here was compiled, and no cost was measured: not the check, nor the printing program.
- Whether GCC 16.2 compares reflections of `static constexpr` members reliably, above all under the sanitizers. `std::meta::reflect_object` is named from memory: it is in none of the GCC tests that were read.
- The recommendation of A over B rests on this and on what Clang does with an annotation. The probe of the slice settles both.
- Whether `annotations_of` works on an enumerator in GCC 16.2. The paper allows it; no test that was read does it. Only alternative B needs it.
- What clangd shows for a header with annotations. The repository says that Clang reads none; it was not tried for this note.
- DO-178C and ISO 26262 were not read. Do not cite this note for what they require.
- Of the pages of sphinx-needs, sphinx-test-reports and Allure only the parts named were read.
- How an ESP-IDF build puts a commit into its image. ESP-IDF has an application description with a version for it. `recalled`
- No export was written or read by a tool. What GitLab, Jenkins and Allure do with ours is from their pages.
- Whether GitHub reads JUnit XML by itself today: a search found only third-party actions, and GitHub's own pages were not searched through.
- ReqIF was not read, nor which tools import it.
- The toy project of the CTest findings ran on a Mac with CTest 4.4.3. The CI image may have another version.

## What was built first, and what the owner decided (2026-12-27)

The owner answered four of the questions above on 2026-12-27:

1. A case with no scenario is a compile error until the code says why.
2. Every case is proved on the board for a release, unless it says why it cannot run there.
3. Recorded board runs are committed in the repository: scenario sentences and numbers from mocked data only.
4. A check by hand may be recorded by an agent too, when it keeps evidence a person can inspect.

`include/crui/features.hpp` is the first part. It differs from the sketches above in three ways, each found by compiling:

- **Two closed structs, no namespaces.** `struct features { struct launcher {...}; };` and `struct journeys { static constexpr crui::journey<...> launcher_pull{...}; };`, read as `crui::every_case_is_verified<features, journeys>()`. A namespace is never complete: a table made from one in an inline variable template would have two values in two files, which the linker does not report. A struct also needs no reflection operator in a program's code, which the editor's Clang cannot read. [verified: `tests/features.cpp`, plain and with `-fsanitize=address,undefined`, GCC 16.2, 2026-12-27]
- **The cases are template arguments of the journey**, `crui::journey<&a_pull, features::launcher::pull>`, not a member `.verifies = crui::cases<...>`. The function is the first argument, so the runner's table holds it and a scenario has one declaration, not a function and an object that could disagree.
- **A journey says where it cannot run, not a case.** `.place = crui::on_desk<"why">` on the journey; a case whose every journey stays on the desk is then known from the tables, with the journeys' reasons, so the case needs no second reason.

Measured while building it:

- `std::meta::reflect_object` of a case compares equal to the template argument of the journey that names it, also under the sanitizers' flags. [verified: the probe and `tests/features.cpp`, 2026-12-27]
- A row for `std::define_static_array` cannot hold a pointer to a string literal (`reflect_constant failed`), and neither can a value read with `std::meta::extract<T>` when `T` holds one. The tables hold texts made by `std::define_static_string`, and a sentence is read by reference. [verified: GCC 16.2, 2026-12-27]
- A function pointer, also of a function with internal linkage, is kept in such a row. [verified: GCC 16.2, 2026-12-27]

Not built yet: the name of a scenario in its run lines, `features.json` and `run.json`, the exports, the tool that joins them, the manual, a check by hand, and the screens no feature names.

## What was built next (2026-12-28)

`features.json` and the tool that joins it with runs, as "The list as data" and "What was proved" above describe, with these differences:

- **The runner prints the document** (`watch_scenarios --features`), not a program of its own: the tables hold the scenarios' functions, so a program that prints them links every scenario anyway. [verified: the link of a separate program failed, 2026-12-28]
- **No `screens`, `file` or `needs`** in the document: the code declares none of them yet.
- **A scenario says `board` and `why`**, from `crui::on_desk`. A case has no `proof` member: where it is proved follows from its scenarios.
- **`tools/features.py`** has `list`, `show` and `missing`, and the states proved, proved before, passed with changed files, failed, did not end, not run and left out. "Cannot run there" and "by hand" wait for `.needs` and for the record of a check by hand. The manual, the exports and `VERIFIED-BY` are not built: a run says the scenario's name in its `JOURNEY` line, which is the join.
- **A run document's commit is checked before git sees it**: only an object name passes. [verified: `tools/test_features.py`, 2026-12-28]
- The watch's first join, with the board runs of 2026-12-28: 91 cases; on the board 81 proved, 5 left out with a reason, 5 open. [verified: `features.py list`, 2026-12-28]

## The manual (2026-12-28)

Built as the owner chose on 2026-12-27 ("Scenarios plus agent prose", Markdown and HTML, pictures from the desk on sample data): `tools/manual.py`, `cmake/manual.cmake`, `docs/manual.md`, the watch's page `examples/watch/manual/README.md`. Mark: built and measured here.

- **The page chooses, the tool fills.** A first idea was one marked scenario for each feature. It did not hold for the watch: a chapter needs several scenarios (the map has six) and only some steps of each, because the first steps bring the program to its start. So the page names scenarios and step ranges, and the features data only says which feature has no chapter.
- **Pictures are compared by pixels.** The same screen compressed by two zlib versions differs in bytes, so a byte compare of a committed picture with a run's would fail on another machine.
- **Measured on the watch:** 12 chapters, 24 blocks of steps, 83 pictures, 920 KB beside the page; the HTML file with the pictures inside is about 1 MB.
- **Not built:** PDF (the owner chose none), a manual in a second language, pictures from a device.
- **A screen cannot show everything.** A screenshot holds no brightness, so the row of the arm that goes down showed the same screen three times and was left out; the row of the tile that chooses how the watch calls ended where it began, until each tap became a step. A manual needs a step whose screen differs.
- **Step sentences are manual text** (2026-12-29): three sentences of the watch said test setup ("with a place told", "The receiver knows the place, and the service answers") and were reworded in the scenarios, and the call tile got a step for each tap so that each screen differs. The manual's test failed on the change and passed after a sync, as designed.

