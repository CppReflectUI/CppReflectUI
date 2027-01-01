---
name: write-manual
description: Use when a developer asks for a user manual, user guide or help pages of a CppReflectUI program, or asks to update one after the program changed. The manual is written from scenarios that passed, with the screens the run took, and a build's test keeps it true.
version: 0.1.0
---

# Writing the manual of a CppReflectUI program

The manual is one Markdown page. You write the prose; [tools/manual.py](../../tools/manual.py) fills in what each feature tells and the steps and screens of scenarios that passed. The page for people is [docs/manual.md](../../docs/manual.md); read it first, this skill holds no copy of it.

## Before you write

1. The program states its features and journeys ([docs/features.md](../../docs/features.md)) and commits them as `features.json`. Without that, do that first.
2. Run the program's scenarios on the desk with screenshots, so that there is a `run.json` and a directory of pictures ([docs/scenarios.md](../../docs/scenarios.md)). A program that has no runner yet gets one from the library, never a hand-written one: `crui::scenario_host` in its `main` and one call of `cppreflectui_scenario_tests` in its CMake file (the section "The program that runs them" of that page; [examples/coffee/7-service/scenarios/main.cpp](../../examples/coffee/7-service/scenarios/main.cpp) is a whole one). The scenarios move the finger with `crui::tap`, `crui::press_and_hold` and `crui::drag` (the section "The finger").
3. `python3 tools/manual.py new <page> --features features.json --title "..."` for a first page, or open the existing one.

## Writing

- Write for the person who uses the device, never for its developer: no state, no widget, no test word.
- Say only what a block under the sentence shows, or what a case of the feature says. A claim that no scenario shows is taken out, or a scenario is written for it first.
- Choose for each chapter the scenarios a user would follow, and a range of steps that leaves out the steps that only bring the program to its start.
- A step sentence that reads as test setup ("with a place told") is reworded in the scenario, where it is written. Never edit the lines inside a block: `sync` writes them again.
- A feature the user is told nothing of gets `.chapter = crui::no_chapter<"why">` in the code, with the real reason.

## After each change

1. `python3 tools/manual.py sync <page> --features ... --run ... --screenshots ...`
2. Look at every row you changed: as an agent, `python3 tools/manual.py sheet <page> --out sheet.png` and read each picture it names: it lays the rows of screens out as the page does and says which line of the page each row is. A person opens `python3 tools/manual.py html <page> --out manual.html`. `html` writes the page as it stands, also one that `check` refuses, so run `check` first. A screen that does not show what its sentence says is a finding about the scenario or the program, and is reported, not hidden by another range.
3. `python3 tools/manual.py check` with the same arguments must print nothing.

The pictures come from the desk run on sample data. Never put a capture of a device that shows a person's own data into the manual.
