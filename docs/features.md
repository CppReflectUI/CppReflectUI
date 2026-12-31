# Features: what the program promises, read by the compiler

A program's features are written down once, in code: each feature with its use cases and its edge cases, one sentence each. A test that is a [scenario](scenarios.md) names the cases it verifies. The compiler then knows both lists, and stops the build for a case that nothing verifies.

Header: `<crui/features.hpp>`

## The features of a program

A program's scenarios include `<crui/features.hpp>` themselves: it is not part of `<crui/all.hpp>`, and the application does not need it.

A feature is a struct inside the struct of the program's features. `crui::feature` says what it is called and what it gives its user, as a manual would. Each `crui::use_case` is something the user does with it, and each `crui::edge_case` an input, a moment or a state that is easy to forget. The name of a case is its C++ name, `basket.add`.

<!-- snippet: tests/features.cpp features -->
```cpp
struct features {
  struct basket {
    static constexpr crui::feature about{.title = "The basket", .tells = "What the buyer has chosen."};
    static constexpr crui::use_case add{.says = "A tap on a thing puts it into the basket"};
    static constexpr crui::edge_case empty{.says = "An empty basket says so"};
    static constexpr crui::use_case smell{.says = "The buyer smells the coffee",
                                          .proof = crui::unverified<"needs a nose">};
  };
  struct till {
    static constexpr crui::feature about{.title = "The till", .tells = "Where the buyer pays."};
    static constexpr crui::use_case pay{.says = "A tap on PAY ends the sale"};
  };
};
```

A case that nothing verifies yet says so, with the reason: `.proof = crui::unverified<"needs a nose">`. The reason is part of the list, so a reader sees what is not verified and why.

## A journey verifies cases

A `crui::journey` is a scenario's function and the cases it verifies. The member's name is the name of the test, and `.title` is what the scenario is called in a report.

<!-- snippet: tests/features.cpp journeys -->
```cpp
struct journeys {
  static constexpr crui::journey<&a_sale, features::basket::add, features::till::pay> sale{.title = "A sale"};
  static constexpr crui::journey<&nothing_chosen, features::basket::empty> nothing{.title = "Nothing chosen"};
  static constexpr crui::journey<&a_fast_sale, features::till::pay> fast_sale{
    .title = "A sale in a hurry", .place = crui::on_desk<"faster than a till's frame">};
};

static_assert(crui::every_case_is_verified<features, journeys>());
```

A journey names a case as an object. So a case that is renamed or taken away does not compile, and neither does a journey for a case that never was.

`.place = crui::on_desk<"why">` marks a journey that only runs where the clock is moved in steps. A runner on a device leaves it out, and the reason is in the list.

`.chapter = crui::no_chapter<"why">` on a feature says that a manual tells its reader nothing of it, such as a look that several screens share. Every other feature is owed a chapter in the [manual](manual.md).

## What the compiler checks

`crui::every_case_is_verified<features, journeys>()` is true, or the build stops and names every case that has no journey:

<!-- message: features_no_journey -->
```text
error: constexpr message: crui: no journey verifies these cases: basket.empty, basket.full. Name each among the cases of a crui::journey, or say why it has none: .proof = crui::unverified<"why">.
```

A reason that no longer holds stops the build too:

<!-- message: features_stale_reason -->
```text
error: constexpr message: crui: these cases say crui::unverified and a journey verifies them: basket.empty. Take the .proof away: the reason no longer holds.
```

A journey that names no case, the same case twice, something that is no case, or a case of no feature is refused where it is written. So is a feature that does not say what it is, and a journey with no title.

The check says that each case has a test. Whether the test holds is what a run says.

## The lists as data

A program that runs the journeys, or prints the features, reads them as tables that the compiler made:

| Table | One row for | Holds |
|---|---|---|
| `crui::traced_cases<features>` | each case | the feature's name, title and what it tells, the case's name and sentence, whether it is an edge case, and why it has no journey |
| `crui::traced_journeys<journeys>` | each journey | its name, its title, its function, and why it stays on the desk |
| `crui::traced_links<features, journeys>` | each case a journey verifies | the journey's name, the feature's name and the case's name |

A runner goes through the journeys, so a new one needs no line in a list of its own:

<!-- snippet: tests/features.cpp run -->
```cpp
  for (const auto& one : crui::traced_journeys<journeys>) {
    if (std::string_view{one.desk_only}.empty()) one.run(things);
    ++ran;
  }
```

The functions of a program's journeys have one type, because they are run from one list.

## The features as a file

Tools that are no C++ read the same lists as one JSON document. `<crui/features_json.hpp>` makes it from the tables:

<!-- snippet: tests/features_json.cpp document -->
```cpp
  const std::string document = crui::features_json<features, journeys>();
```

A program of the project prints it, the file is committed beside the program, and a test fails when the two differ. So a change of a feature shows in a pull request, and an agent reads the list without a build. Two CMake functions do the rest:

```cmake
cppreflectui_features_data(watch_scenario_features PROGRAM watch_scenarios ARGUMENT --features DATA features.json)
cppreflectui_feature_scenarios(scenarios DATA features.json EXCEPT "^settings_")
```

The first is the test of the file. The second gives the names of the scenarios in it, from which a project makes one test for each: a new journey then needs no line in a list of tests. `cppreflectui_scenario_tests` calls both and makes the tests, their report and the manual's check in one call ([Scenarios](scenarios.md), "The program that runs them"). The document holds what the code declares and no result of a run. Its form is `docs/reference/features.schema.json`:

| Member | Holds |
|---|---|
| `features` | each feature: `id`, `title`, `tells`, and its `cases` |
| a case | `id` (`launcher.pull`), `kind` (`use` or `edge`), `says`, the `scenarios` that verify it, and `unverified` with the reason when it has none |
| `scenarios` | each journey: `name`, `title`, the cases it `verifies`, whether it runs on a `board`, and `why` not |

`tools/features.py` joins the file with the run documents that `tools/scenario_report.py --json` writes ([Scenarios](scenarios.md)), and says of each case whether it is proved, on the desk and on a board:

```text
python3 tools/features.py list examples/watch/features.json --runs <run documents or directories>
python3 tools/features.py show examples/watch/features.json launcher --runs ...
python3 tools/features.py missing examples/watch/features.json --board --runs ...
python3 tools/features.py missing examples/watch/features.json --desk --runs ...
```

`missing` asks about one place, `--desk` or `--board`, and exits 1 while a case is not proved there.

| State | Meaning |
|---|---|
| proved | every scenario that verifies the case and runs there passed in its newest run |
| proved before | with `--repo`: it passed, and something under the paths of `--under` changed since the run's commit |
| passed with changed files | with `--repo`: it passed in a tree with changed files, or the run names no commit |
| failed, did not end | one of its scenarios did, in its newest run |
| not run | one of its scenarios has no run there |
| left out | the code says why: `crui::unverified`, or every scenario of the case stays on the desk |
| checked by hand | on a board: the case is left out there, and a hand check of it is on record (below) |

`missing` ends with 1 while it lists a case, so a release can ask it. `--json` prints the joined lists for another tool.

## What a hand checks on a board

A case that is left out on a board cannot be proved there by a run: a flick is shorter than a frame of the board, or the test program keeps no setting. Such a case is checked on the board by hand. `tools/hand_checks.py` writes the list and keeps the record:

```text
python3 tools/hand_checks.py list examples/watch/features.json --runs <directory of the board's documents>
python3 tools/hand_checks.py record examples/watch/features.json <checks.json> settings.kept --kind camera --evidence <file> --image <firmware file> --place <board> --by agent --commit <commit>
python3 tools/hand_checks.py verify <checks.json> <files of evidence>
```

`list` prints a Markdown list to tick: each case with the reason it gives, the scenarios to follow by hand, and its check when one is on record. `list --open` exits 1 while a case has no check that counts, so a release can ask it, and `--json` prints the cases for another tool. `record` adds a check to a document of hand checks (`docs/reference/hand-checks.schema.json`) and refuses a case that a scenario can prove on a board: for such a case a hand check is no proof.

| Member of a check | Holds |
|---|---|
| `case`, `date`, `commit` | which case, the day, and the commit of the program that ran |
| `by` | `person`, or `agent`: an agent may check when it keeps evidence a person can inspect |
| `image` | the firmware file that ran: its name and SHA-256 |
| `evidence` | the kind of the file that shows the check (`camera`, `screen`, `recording`, `console`) and its SHA-256 |
| `note` | one sentence a reader of the record needs |

The document holds no path and no name of the evidence, so it can be committed when the evidence cannot: a camera frame or a capture of a screen with a wearer's data stays with whoever checked, and `verify` says for such files which checks they are the evidence of. A document of hand checks lies beside the run documents; `tools/features.py` reads it from `--runs` and counts its cases as checked by hand. With `--repo`, a check counts until something under the paths of `--under` changes after its commit: the case is then "proved before", and the list asks for it again.

## What it costs

The header is read only by the files of a program's scenarios. The tables are constants: text and function addresses in read-only memory, and nothing is allocated. `<crui/features_json.hpp>` allocates the text of the document and is for a program of the desk. Compile time: not measured yet.

## Names

`crui::feature`, `crui::use_case`, `crui::edge_case`, `crui::unverified`, `crui::case_proof`, `crui::journey`, `crui::on_desk`, `crui::journey_place`, `crui::no_chapter`, `crui::feature_chapter`, `crui::sentence`, `crui::every_case_is_verified`, `crui::traced_cases`, `crui::traced_journeys`, `crui::traced_links`, `crui::traced_case`, `crui::traced_journey`, `crui::traced_link`, `crui::features_json`.
