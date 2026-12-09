# Contributing and funding

How to help CppReflectUI grow: fund an item of the roadmap, sponsor the work, ask the author for support, or contribute code and pages.

CppReflectUI is MIT and stays so. Work that someone funds is built in the open, and every user gets it.

## Four ways to help

| Way | For | How |
|---|---|---|
| Fund an item of the roadmap | A company that needs a feature, a port or a target | An issue of the [partnership template](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml), then a one-time payment |
| Sponsor the work every month | People and companies who use CppReflectUI | GitHub Sponsors, in four tiers |
| Commercial support from the author | A team that ports a UI or starts a product | An issue of the same template |
| Contribute | Everyone | A bug report, an example, a port, a page or a fix: [CONTRIBUTING.md](../CONTRIBUTING.md) |

## Fund an item of the roadmap

Each item of the roadmap below has a size and a link, "Fund or build this", that opens an issue of the partnership template with the item filled in. Say what you need it for, and when. Something that is not on the roadmap is welcome too.

A size is the work of one person, and an estimate, not a price: S is up to a week, M two to four weeks, L five weeks or more. The issue settles the scope and the price.

The payment is a one-time GitHub sponsorship. An organisation may pay by a GitHub invoice instead, which GitHub offers from $5,000 ([GitHub Sponsors](https://docs.github.com/en/sponsors)). The work is then done in the open, in pull requests that anyone can read.

## Sponsor the work every month

GitHub Sponsors has four monthly tiers:

| Tier | A month | What it brings |
|---|---|---|
| Supporter | $5 | Thanks, and the work goes on |
| Backer | $25 | Your name in the README |
| Company | $250 | Your logo on the site and in the README |
| Partner | $1,000 | Your logo, and a call every quarter about the roadmap |

There is no one-time tier: one-time money funds an item of the roadmap, as above. Until the Sponsors profile is live, the Sponsor button of the repository opens the partnership template.

## Commercial support from the author

The author of CppReflectUI helps teams with a port from another toolkit, a review of their screens and code, or training. Ask in an issue of the [partnership template](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml) and say what you would like. The issue is public: write only what you may share, and say if you would rather go on in private.

## Contribute

[CONTRIBUTING.md](../CONTRIBUTING.md) says how to build, which checks a change must pass, how to sign off a commit, and how to say that an AI agent helped.

A good start is an issue labelled [good first issue](https://github.com/CppReflectUI/CppReflectUI/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22good%20first%20issue%22). A bug report with the smallest code that shows it is a contribution too: [report a bug](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=bug.yml).

## The roadmap

<!-- roadmap:start (written by tools/roadmap.py from docs/roadmap.json: do not edit) -->

**0.3.** The next release: a rotary encoder, a size gate for the microcontroller build, and the first screens of a watch on a round display.

- [A rotary encoder and a focus order](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/input-devices.md) (M): crui::encoder: a knob or a bezel as an object of the program, fed turn by turn, with the focus order of its display. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=encoder&title=Fund+or+build%3A+A+rotary+encoder+and+a+focus+order).
- [A size budget for the microcontroller build](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/size-vs-c.md) (S): The flash, the RAM and the heap of the Cortex-M4 slice, and its distance to the same screen in C, judged every night: a rise fails the run. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=size-gate&title=Fund+or+build%3A+A+size+budget+for+the+microcontroller+build).
- A watch: the first three screens (M): A watch face with complications, quick settings and a volume ring turned by the bezel, on a round screen, from a mock-up in Signal. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=watch-first-cut&title=Fund+or+build%3A+A+watch%3A+the+first+three+screens).
- [Clean a Penpot export](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/design-tools.md) (S): tools/dtcg_fix.py also removes the null group $type members and the root $themes and $metadata that Penpot writes, so an export is a valid Design Tokens Format file again. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=dtcg-fix-penpot&title=Fund+or+build%3A+Clean+a+Penpot+export).

**1.0.** What a product team needs before it ships on a microcontroller. Every item here is done before 1.0, and the stability promise starts with it.

- [A real board](https://cppreflectui.github.io/status.html#gap-real-board) (M): The watch on a microcontroller board with a round display: a display driver whose transfer ends later, a hardware tick and a touch controller. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=real-board&title=Fund+or+build%3A+A+real+board).
- A watch: every screen (L): The launcher that zooms, the gallery of faces, the agenda, navigation, cards, the media player and a game. Each gap a screen meets is closed in the library first. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=watch&title=Fund+or+build%3A+A+watch%3A+every+screen).
- [A keypad and hardware buttons](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/input-devices.md) (S): crui::keypad over the queue and the focus order of the encoder, and input fed from an interrupt. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=keypad&title=Fund+or+build%3A+A+keypad+and+hardware+buttons).
- [A fixed memory region for a screen](https://cppreflectui.github.io/status.html#gap-memory-region) (M): A screen that takes its memory from a region the program names, with its size known when it compiles. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=memory-region&title=Fund+or+build%3A+A+fixed+memory+region+for+a+screen).
- [Components](https://cppreflectui.github.io/status.html#gap-components) (L): Reusable parts with their own state, parameters and slots, used several times in a tree. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=components&title=Fund+or+build%3A+Components).
- [Children that a widget makes itself](https://cppreflectui.github.io/status.html#gap-add-calls) (M): Tabs, menu pages, chart series and list items as nodes of a tree: crui::tab, crui::menu_page, crui::series, crui::list_item. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=child-nodes&title=Fund+or+build%3A+Children+that+a+widget+makes+itself).
- [Long lists](https://cppreflectui.github.io/status.html#gap-lists) (M): A list that keeps only the rows that fit and refills them as they scroll in, and views that sort or filter a list without copying a row. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=long-lists&title=Fund+or+build%3A+Long+lists).
- [Translations](https://cppreflectui.github.io/status.html#gap-translations) (M): Text per language, plural forms and a switch of language at run time. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=translations&title=Fund+or+build%3A+Translations).
- [Position and size that follow a state](https://cppreflectui.github.io/status.html#gap-bind-layout) (S): x, y, width and height bound to a state, and a text that formats several values. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=bind-layout&title=Fund+or+build%3A+Position+and+size+that+follow+a+state).
- [A page that follows the finger](https://cppreflectui.github.io/status.html#gap-input-vectors) (M): A sideways drag moves the page and its neighbour with the finger; on release the page settles with the transitions it already has. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=finger-page&title=Fund+or+build%3A+A+page+that+follows+the+finger).
- [An installed package](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/install-and-export.md) (S): find_package(cppreflectui) beside FetchContent, and a released tag to fetch instead of main. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=install&title=Fund+or+build%3A+An+installed+package).
- [The stability promise](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/stability.md) (S): From 1.0 a public name is removed only after a release that marks it deprecated. Until then names can change, and the changelog lists each one. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=stability&title=Fund+or+build%3A+The+stability+promise).

**Later.** Not scheduled. The order follows what users and funders need, and may change.

- [Media player port](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/port-media-player.md) (M): Qt Quick's Media Player demo, audio only: player, playlist, metadata, tracks and settings. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=port-media-player&title=Fund+or+build%3A+Media+player+port).
- [Thermostat port](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/port-thermostat.md) (M): Qt Quick's Thermostat demo at 800 x 480: rooms, a dial, a schedule, statistics and settings. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=port-thermostat&title=Fund+or+build%3A+Thermostat+port).
- [A style that follows any state](https://cppreflectui.github.io/status.html#gap-runtime-theming) (M): A style property bound to any state. Today a theme and a look follow the mode of a display. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=style-follows-state&title=Fund+or+build%3A+A+style+that+follows+any+state).
- [More gradients](https://cppreflectui.github.io/status.html#gap-gradients) (S): Diagonal gradients and gradients with several stops. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=gradients&title=Fund+or+build%3A+More+gradients).
- [LVGL's symbols with a drawn font](https://cppreflectui.github.io/status.html#gap-font-symbols) (S): A drop-down list's arrow and LVGL's other symbols beside a font that the compiler draws. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=font-symbols&title=Fund+or+build%3A+LVGL%27s+symbols+with+a+drawn+font).
- [Several windows, and a close request a task awaits](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/input-devices.md) (M): One wait over every source of the application's loop, so that each window waits on its own events, and a close request that a task can co_await. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=windows&title=Fund+or+build%3A+Several+windows%2C+and+a+close+request+a+task+awaits).
- The library as a C++ module (M): import crui; next to the headers. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=module&title=Fund+or+build%3A+The+library+as+a+C%2B%2B+module).
- [More of LVGL's examples](https://github.com/CppReflectUI/CppReflectUI/blob/main/examples/README.md) (M): LVGL's remaining widget, layout, style, event, animation and scroll examples, each compared pixel for pixel with the C original, then the larger demos. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=lvgl-examples&title=Fund+or+build%3A+More+of+LVGL%27s+examples).
- [Migration skills](https://cppreflectui.github.io/status.html#gap-migration-skills) (L): A skill for each toolkit, with scripts that list a project's screens, assets, fonts and colours and write the first token file. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=migration-skills&title=Fund+or+build%3A+Migration+skills).
- [Design tools through agents](https://cppreflectui.github.io/status.html#gap-design-tools) (M): Tokens from Figma, Penpot and Claude Design, written by an agent and checked by the compiler. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=design-tools&title=Fund+or+build%3A+Design+tools+through+agents).
- [Live preview](https://cppreflectui.github.io/status.html#gap-live-preview) (L): A server that rebuilds on save and shows the screen in a browser, with a tree inspector. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=live-preview&title=Fund+or+build%3A+Live+preview).
- Linter, profiler, debugger (L): Tools that a person or an agent drives through the agent kit. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=dev-tools&title=Fund+or+build%3A+Linter%2C+profiler%2C+debugger).
- More documentation (M): A reference page for each widget, written from the reference data, a catalogue of the compiler's messages, and a decision guide for each toolkit. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=more-docs&title=Fund+or+build%3A+More+documentation).
- [Design showcase](https://github.com/CppReflectUI/CppReflectUI/tree/main/design/signal) (L): Signal for a family of eight devices: the mood boards and the system are done; the device screens and their firmware follow. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=design-showcase&title=Fund+or+build%3A+Design+showcase).
- [The browser, through WebAssembly](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/web-target.md) (L): A supported WebAssembly target, once a GCC release builds for it: today a nightly job uses GCC trunk with a third-party back end. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=browser&title=Fund+or+build%3A+The+browser%2C+through+WebAssembly).
- [Android Automotive OS and Android](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/targets-and-safety.md) (L): A manufacturer's own screens as native code, built with a GCC 16 cross compiler for Android and drawn into the window of a native activity. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=android&title=Fund+or+build%3A+Android+Automotive+OS+and+Android).
- [A route for products with a safety goal](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/lvgl-safe.md) (L): CppReflectUI has no safety certificate. The route studied is a UI beside a small certified renderer that draws the telltales, or a generator of C for LVGL Safe. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=safety-route&title=Fund+or+build%3A+A+route+for+products+with+a+safety+goal).
- [Other back ends](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/back-ends.md) (L): The same trees, states, tokens and checks over a UI library other than LVGL. [Fund or build this](https://github.com/CppReflectUI/CppReflectUI/issues/new?template=partnership.yml&item=other-back-ends&title=Fund+or+build%3A+Other+back+ends).

<!-- roadmap:end -->

The [status page](https://cppreflectui.github.io/status.html) shows what works today, with the header and the test behind each feature.
