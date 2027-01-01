# A manual: written from the scenarios that passed

A program's manual is a Markdown page that a person or an agent writes, with two kinds of blocks that a tool fills in: what a [feature](features.md) tells of itself, and the steps of a [scenario](scenarios.md) with the screen each step left. The tool takes the steps and the screens from a run in which the scenario passed, so the manual shows nothing the program does not do. A build's test fails when the page no longer matches the run.

Tool: `tools/manual.py`. CMake: `cppreflectui_manual`. It is marked experimental: the marks of a page may change until a second program uses them.

## The page

```markdown
## The basket

<!-- feature: basket -->
<!-- /feature -->

A tap on a thing puts it into the basket.

<!-- steps: sale 2-4 -->
<!-- /steps -->
```

`<!-- feature: name -->` opens the chapter of a feature, and the tool writes the feature's `.tells` into it. `<!-- steps: name -->` shows a scenario: a table with what the user does in the first row and the screen under it, four steps to a row. `2-4` shows those steps only and `2` that step alone, and the page counts the steps it shows from 1 again, so a chapter can leave out the steps that only bring the program to its start. The lines between the blocks are the writer's and the tool never changes them.

`python3 tools/manual.py new <page> --features features.json --title "..."` writes a first page with a chapter for each feature and its first scenario.

## What the tool refuses

- A feature has one chapter, or says in the code why it has none: `.chapter = crui::no_chapter<"why">`.
- A chapter shows at least one block of steps.
- Steps stand in the chapter of a feature whose cases the scenario verifies.
- Only a scenario whose verdict in the run is `passed` is told. One that failed, did not end or was left out stops `sync` before it writes anything.
- A step whose picture the run did not keep is refused: the run is written with `--screenshots`.

## The pictures

`sync` copies the screens the page shows into `pictures/` beside the page, compressed again, and removes the ones no block shows any more. `check` compares each picture with the run's by its pixels, so a screen that changed by one pixel fails. The pictures come from the desk run, where the program shows sample data.

## In a build

```cmake
cppreflectui_manual(shop_manual PAGE manual/README.md FEATURES features.json
                    RUN ${report}/run.json SCREENSHOTS ${runs}/screenshots REPORT shop_report)
```

The test runs `manual.py check` after the report `REPORT` was written (`cppreflectui_scenario_report`). After a change that moves a screen: run the scenarios, then `python3 tools/manual.py sync` with the same arguments, read the page, and commit it with its pictures.

`python3 tools/manual.py html <page> --out manual.html` writes one HTML file with the pictures inside it (it needs pandoc).

`python3 tools/manual.py sheet <page> --out sheet.png` writes the screens of the page as one picture, a row of the page as a row of the sheet with a gap where a step left the screen as before, and says for each row which line of the page it is and which pictures it holds. It is for a reader that reads pictures and opens no page, an agent that checks the manual it wrote; a long manual is several sheets, `sheet-1.png`, `sheet-2.png`. It needs nothing but Python.

## An example

[The watch's manual](../examples/watch/manual/README.md) is written this way from the scenarios of `examples/watch`.
