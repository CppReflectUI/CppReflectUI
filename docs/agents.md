# Building UIs with agents

How an AI agent writes, ports and checks a CppReflectUI screen: what to give it, the loop it works in, and what the person still decides.

CppReflectUI was built with agents, and is made for them: the pages are Markdown, a mistake is a compile error that names its fix, and the program can show an agent what it drew. Claude Code gets a plugin with skills; any other agent reads the same pages and compiler messages.

## Set up

### Claude Code

The repository is a Claude Code plugin. Add it once:

```text
/plugin marketplace add CppReflectUI/CppReflectUI
/plugin install cppreflectui@cppreflectui
```

Its skills point to the pages of this documentation and hold no copy of them:

| Skill | What it does |
|---|---|
| [write-ui](../skills/write-ui/SKILL.md) | Sends the agent to the page of each feature and to the rules, and says what to do with a missing header or another build error |
| [settings](../skills/settings/SKILL.md) | Asks what the program runs on and what the project forbids, and writes the settings file `cppreflectui.json` with its CMake line |
| [sync-signal](../skills/sync-signal/SKILL.md) | Compares Signal, the built-in design system, with its copy in Claude Design, and writes a change back only with the person's yes |
| [research](../skills/research/SKILL.md) | Points to what is already known about LVGL, C++26, other frameworks and device UIs, with sources, before a web search |

### Any agent

Nothing below needs Claude Code.

- **The documentation as Markdown.** [llms.txt](https://cppreflectui.github.io/llms.txt) lists every page with one line about it; [llms-full.txt](https://cppreflectui.github.io/llms-full.txt) holds them all in one file; each page is also published as `.md` beside its `.html`. Give an agent the address of `llms.txt` first.
- **Code that a test built.** A guide's code is a part of a file that the tests compile ([Writing good CppReflectUI code](rules.md) says which rules it follows), so an agent copies a form that works today.
- **Compile errors that say the fix.** A wrong property, unit, id, token or header stops the build with a message that names what is valid, and each message is pinned by a compile-fail test. When the build says `main.cpp:12: crui::list needs #include <crui/list.hpp>`, the fix is that line ([Which header](which-header.md)).
- **An editor that knows the API.** clangd reads stub headers of the public API, so an agent that works through an editor gets completion and marks on a wrong name ([Editor support](editor-support.md)).
- **A program that shows its screen.** `crui::write_png` writes what a display shows as a PNG file, and an MCP server inside the program lets an agent load a screen, patch it, read its tree and take a screenshot ([Agent kit](agent-kit.md)).

## The loop

An agent that writes a screen works in a short loop, and each turn ends in something it can check:

1. **Write** the tree, in the form of the page it read.
2. **Compile.** A mistake comes back as a message with the fix; the agent applies it as it stands.
3. **Run** the program on the host, with no display: the screen is drawn into memory.
4. **Look.** The program writes its screen with `crui::write_png`, or the agent asks the MCP server for a screenshot and the widget tree, with every widget's place in pixels.
5. **Compare** the picture with the mock-up, or with the original of a port, and go back to 1.

When the picture is right, it becomes a reference: a test compares it on every pull request, as `quick_start_picture` does for the [quick start](quick-start.md).

## From a mock-up: the coffee machine

The [tutorial](tutorial.md) builds the touch panel of a coffee machine, 480 x 320, in seven programs. Agents built it from a mock-up, and the person who owns the project made the decisions. This is what happened, from 2026-11-26 to 2026-11-29.

![The screen Choose a drink, drawn by step 7 of the tutorial: four tiles with a photo, a name and a price, Espresso chosen, and a Next button](media/coffee-7.png)

**The mock-up came first.** [design/coffee/mockup.html](../design/coffee/mockup.html) shows every screen at 1 : 1 in Signal, with the review that led to it and its motion. Its README writes the layout as formulas of tokens: a header of `target`, a footer of `target + space-4`.

**An agent compared the mock-up with the library.** For each need of the mock-up it read the code on `main` and said whether it worked. Eight needs had no feature:

| Need of the mock-up | What was built | Pull request |
|---|---|---|
| Steam that fades and rises, a press that shrinks | `crui::animate` of style values, `crui::in<"part", "state">` | #254 |
| A steam mask tinted by a token | `crui::mask_file`, an alpha-only picture | #256 |
| Back, tick, gear, plus and minus | Phosphor's icons by name, `crui::icon<"gear">` | #262 |
| The durations and curves of the motion | Signal's motion tokens | #251 |
| Day and Dark on the service page | `display.follow(mode, {day, dark})` | #265 |
| Swipes between the steps, a hold to cancel | `crui::swiped`, `crui::hold`, the pointer's limits as tokens | #266 |
| Pages that slide the way they go | back transitions of `crui::shown` | #269 |
| A page that follows the finger | not built: on the [roadmap](https://cppreflectui.github.io/status.html#roadmap) for 1.0 | |

A ninth came up while the screens were built: looks whose colours follow the mode, `.look = crui::mode_look<"tile">` (#276).

**The person decided:**

- to use the mock-up as a test of the library: a missing feature is built in full, not worked around in the example;
- the shape of each new API, in a short interview before its agent started;
- the soft, layered steam over a player of video frames, and photos of the drinks generated for the repository;
- that all seven steps follow the mock-up's layout from the first one, and grow richer step by step;
- the order: the features first, then the screens; and that the page that follows the finger waits for the next release.

**The agents then built** each feature in a pull request of its own, with a compile-fail test for every new message, a page in this documentation and the status page updated, and then the seven steps (#258 to #312). Each pull request showed the pictures that CI drew beside the mock-up's screens. The picture of every step is now a reference that a test compares.

## Migrating with an agent

There is no migration skill yet: a skill for each toolkit is an [item of the roadmap](https://cppreflectui.github.io/status.html#roadmap-migration-skills). What exists today is a page for each toolkit and a port of a whole application, which an agent can follow step by step. The [port of Slint's printer panel](port-slint-printer.md) is the worked example.

1. **The concept map.** Give the agent [Coming from Slint](from-slint.md), [Qt Quick](from-qt.md) or [TouchGFX](from-touchgfx.md). Each maps the toolkit's concepts to CppReflectUI and lists what is not there yet. Ask it to list the source's components, properties, models, states, animations, texts, fonts, images and themes, and to check each against the map.
2. **The decisions.** The page lists the decisions a port must make before its code: translations, lists and themes. These are the person's. The agent lists them with what it found.
3. **Screens, assets and fonts.** The agent copies the pictures and fonts the licence allows, with their notices, as the printer port does in its `NOTICE.md`.
4. **The token file.** The source's colours, sizes, radii, durations and curves become a Design Tokens Format file, and each font a typography token ([Design tokens](tokens.md)). A style then takes tokens only.
5. **Screen by screen.** One file for each page: a constant tree and the function that mounts it. The agent builds each page as soon as it is written, and reads the compiler's messages as it goes.
6. **Pictures.** Each page writes its PNG; the agent puts it beside a screenshot of the original at the same size. Once they agree, a test compares every page, as `tests/ports_printer.cpp` does.
7. **What differs.** The agent writes down each thing that was left out or changed and why, as the printer port's README does under "What differs from the original".

## Where the person stays

An agent does the reading, the writing and the comparing. These stay with a person: the decisions a port or a feature needs, the shape of a new API, what a design should look like, a write back to a design tool, and the merge.

## Next

- [Agent kit](agent-kit.md): the MCP server, run-time documents and the tree dump.
- [Writing good CppReflectUI code](rules.md): the rules an agent's code follows.
- [Quick start](quick-start.md): the smallest program to begin from.
