# Match

`crui::match` chooses by value and is checked at compile time: every value has exactly one arm.

Header: `<crui/crui.hpp>`, the core.

## A choice by value

The shape is that of the pattern matching proposed for C++29 (P2688):

```cpp
enum class mode { off, eco, sport };

const char* name = crui::match(m)(
  crui::is<mode::off>.then([] { return "Off"; }),
  crui::is<mode::eco>.then([] { return "Eco"; }),
  crui::is<mode::sport>.then([] { return "Sport"; })
);

int level = crui::match(n)(crui::is<1, 2>.then([] { return 0; }), crui::otherwise.then([] { return 1; }));
```

## What the compiler checks

For an enum, reflection checks that every enumerator has exactly one arm. Leave one out, and the build stops:

<!-- message: match_missing_case -->
```text
error: static assertion failed: crui::match does not cover: sport. Add an arm for each, or a last arm `crui::otherwise.then(...)`.
```

These stop the build too, each with a test of its own in `tests/fail/`:

- two arms for one value (`match_duplicate_case`);
- an arm with a value of another enum (`match_other_enum`);
- an `crui::otherwise` that can never match, because the arms cover every value (`match_redundant_otherwise`);
- no `crui::otherwise` on a type whose values cannot be listed, such as `int` (`match_needs_otherwise`);
- an `crui::otherwise` that is not the last arm, or two of them (`match_otherwise_not_last`, `match_two_otherwise`);
- a matcher kept in a variable: `crui::match(value)(arms...)` is one expression (`match_stored`).

## Where else it is used

The arms of `crui::shown`, which shows a tree for each value of a state, are the same patterns: [Pages that follow a state](mounting.md#pages-that-follow-a-state).
