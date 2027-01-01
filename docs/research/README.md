# Research notes

These files hold what has already been looked up for CppReflectUI, with sources. Read the topic file before a web search. Add what you find to it in the same change.

## Topics

| File | What it answers |
|---|---|
| [lvgl-upstream.md](lvgl-upstream.md) | LVGL releases and what v10 removes. Its machine-readable API, introspection, observer, XML and Pro, styles, assets, threading, memory and testing. Existing C++ wrappers, name conflicts, and what the maintainers want. |
| [cpp26.md](cpp26.md) | Pattern matching papers. The compile-time cost of reflection. How others read semantics from doc comments. The boost-ext/ut configuration pattern. Coroutines on microcontrollers. |
| [example-ports.md](example-ports.md) | The examples of Qt, Slint, TouchGFX, emWin, Embedded Wizard, Crank and Altia: what exists, under which licence, and what we may do with it. |
| [port-thermostat.md](port-thermostat.md) | The design of the port of Qt Quick's Thermostat demo: its licences, screens, state, files and tests, and the gaps to settle first. |
| [port-media-player.md](port-media-player.md) | The design of a media player port: Qt Quick's Media Player demo or LVGL's music demo, the screens, state, files and tests, and the gaps to settle first. |
| [tutorial-coffee.md](tutorial-coffee.md) | The design of the coffee machine tutorial: what the reader builds, its seven steps as built programs, the layout of a project split into files, its tests, what waits, and the questions for the owner. |
| [device-ui.md](device-ui.md) | What drives the UI of each device class. Standards for process panels, medical alarms and charger prices. Touch target sizes. Text size by viewing distance. |
| [instrument-cluster.md](instrument-cluster.md) | The information hierarchy of a cluster, glance limits, what the steering wheel hides, telltales, warning priority, tyre pressure, speedometer studies. |
| [3d-and-effects.md](3d-and-effects.md) | 3D in LVGL, the plan for microcontrollers, generating 3D models, shadows and blur. |
| [web-target.md](web-target.md) | Whether a CppReflectUI application can run in a browser, and by which route. |
| [targets-and-safety.md](targets-and-safety.md) | Where CppReflectUI can run beyond a GCC host: a browser, Android, Android Automotive OS and iOS, each against the one compiler. Whether a product with a functional safety goal can use it, LVGL Safe, and what the site may say. |
| [agent-docs.md](agent-docs.md) | How a library gives its documentation to AI coding agents: measurements, formats, what other projects ship. |
| [documentation.md](documentation.md) | The documentation programme: the owner's decisions on structure, outline, rules and checks, the audit of every page, what the pilot found, and the plan of every page with its batch. |
| [components.md](components.md) | Components: reusable behaviour and its lifetime, dynamic content on small devices, slots, parameters and invariants, in other frameworks and for our trees. |
| [lists.md](lists.md) | Lists whose rows change: a fixed-capacity model, keyed rows, bindings to a row's fields, the selected row, the heap and code a row costs, and the API of recycling and sorted views. |
| [ported-examples.md](ported-examples.md) | Which of LVGL's widget examples are ported, which can be today, and what each of the others needs from CppReflectUI, grouped by the missing form. |
| [node-storage.md](node-storage.md) | Run-time storage of structural nodes without heap: sized at compile time, placed by the caller, open to new kinds. When a shown tree switches, a style value that follows a state, and what a region for the whole program still needs. |
| [shown-theme-format.md](shown-theme-format.md) | Design of four planned features: a node that shows one of several trees for a state, a look that changes at run time, text from several values in a fixed buffer, and handler arguments injected by reflection. Sketches compiled with GCC 16.2, decisions for the owner. |
| [lsp.md](lsp.md) | Editor support for code that only GCC compiles: clangd and reflection, stub headers, completion inside a string, GCC's diagnostics, what agents can use. |
| [naming.md](naming.md) | Why lvgl26 became CppReflectUI: what LVGL's licence says about its name, the candidates and who holds each, trademarks near the chosen name, and the namespace counts. |
| [install-and-export.md](install-and-export.md) | How a project takes CppReflectUI (FetchContent, `find_package`, a starter), what an installed package must carry, the LVGL dependency and the options, with the choices for the owner. |
| [fonts.md](fonts.md) | LVGL's font format, what its converter does, the TrueType a rasteriser needs, SDF and MSDF, and our spike that rasterises a TTF in the compiler. |
| [image-formats.md](image-formats.md) | Web and embedded image formats: ratio, decoder size and RAM, what decodes line by line, and whether an own format is justified. |
| [images.md](images.md) | What LVGL draws from read-only memory, its compression and decoders, what other frameworks choose at build time, and a rule for the compile-time path. |
| [memory.md](memory.md) | Where CppReflectUI duplicates or copies data that LVGL already holds, what each copy costs in bytes, and which copies can go without changing LVGL. |
| [memory-region.md](memory-region.md) | Everything a CppReflectUI program allocates, measured; how a program declares its whole memory as one typed layout reserved at the start, with LVGL's heap and task frames inside it; how to prove it asks for no more. |
| [size-vs-c.md](size-vs-c.md) | Where the flash, RAM and heap of the Cortex-M4 slice go against the same screen in plain C, measured: the run-time set, contract records, LVGL's configuration, flash per widget, layout, themes, a size gate, and a ranked list of fixes. |
| [web-emulator.md](web-emulator.md) | Whether a small own emulator can run the firmware in a browser instead of QEMU, with a survey of small emulators and measured size and speed. |
| [dev-container.md](dev-container.md) | Which base image and install route give a dev container with GCC 16 on both architectures. |
| [constexpr-limits.md](constexpr-limits.md) | What the constant-evaluation limit costs us: the operations each file needs, what a very high limit risks, and how fonts can need none. |
| [compile-time.md](compile-time.md) | What GCC 16.2 and plugins show about constant evaluation, where the compile time goes (the analyzer, the ports), and a ranked list of levers that cut it. |
| [compile-diagnosis.md](compile-diagnosis.md) | Where the instructions of one file go, part by part: the scans every file repeats, a widget kind, a theme, a font. Fixes ranked by measured gain, and what is GCC's. |
| [header-structure.md](header-structure.md) | What belongs in `<crui/crui.hpp>`: the cost of each header, what other libraries do, the split the owner decided, and the ways to name a missing header. |
| [dependency-cves.md](dependency-cves.md) | Known vulnerabilities in what CppReflectUI builds against, and whether our API makes them reachable. |
| [rust-binding.md](rust-binding.md) | The official Rust binding of LVGL: how it is generated and owned, why it froze on LVGL 8.3.7, what users hit, and eleven lessons for CppReflectUI. |
| [less-boilerplate.md](less-boilerplate.md) | How a port names fewer design tokens and repeats less: looks by name, text by inheritance, trees from enums and annotated members, option lists, a strings file, sub-trees. Counted against Slint. |
| [code-format.md](code-format.md) | How a tree of CppReflectUI should look on the page: the owner's QML-like target, what clang-format can and cannot do, children as arguments, property order, a declarative file, and how to enforce a format. |
| [lvgl-safe.md](lvgl-safe.md) | Whether CppReflectUI can get a second back end over LVGL Safe: its licence, its API in full, a mapping of our widgets and features, a layout computed by the compiler, and three shapes for a safety product compared. |
| [back-ends.md](back-ends.md) | How much of CppReflectUI depends on LVGL, what is generated from LVGL's names, what would carry over to another UI library, and the shapes of a second back end. |
| [app-rules.md](app-rules.md) | Design rules the compiler enforces in a program, text contrast, touch size and glyphs: how a tree learns the display's theme, what a user writes, what the walk over a tree finds in the watch and the examples, what it costs, and what it cannot prove. |
| [settings.md](settings.md) | Project settings in one JSON file: what Cargo, Qt, Zephyr, LVGL, libc++, MSVC and ETL do, the restrictions and what in CppReflectUI needs each, how the compiler reads the file and what it costs, a mismatch between objects, and the setup skill. |
| [dtcg.md](dtcg.md) | The Design Tokens Format 2025.10 against its draft of 2026-09-08, whether a percentage exists, what design tools read, `$extends` and variants, the resolver and colour modules, what our token files and reader do outside the standard, and a plan. |
| [token-references.md](token-references.md) | A project token file that names another file's tokens (`{color.surface}` from Signal's day and dark files): what the Format and Resolver modules 2025.10 say, how the reader would resolve it at compile time, its fit with `crui::mode_look`, three API alternatives and the questions for the owner. |
| [input-devices.md](input-devices.md) | Input devices as objects of `crui::`: what LVGL reads and when, why a short press is missed and how a queue keeps it, pointer first, then keypad, encoder and focus, and an SDL window. Measured on both LVGL versions, decisions for the owner. |
| [design-sync.md](design-sync.md) | Whether a tool can read Signal's design system from Claude Design without a login, which routes exist, and four options to check or sync it: a recorded hash, a manual target, a scheduled job, a build step. |
| [e2e-tests.md](e2e-tests.md) | Tests from the user's side: tools for input and frames, metrics and thresholds for smoothness, a device in the loop and reset detection, five architectures compared, and what the owner decided. |
| [feature-traceability.md](feature-traceability.md) | A program's features, use cases and edge cases where the compiler reads them: prior art (requirements traceability, sphinx-needs, Cucumber, Allure), what GCC 16.2's reflection allows, the design, the forms other tools read (JUnit XML, `needs.json`, CTest's JUnit file measured), and what the owner decided. |
| [task-handles.md](task-handles.md) | A handle that controls the lifetime of a spawned task: what jthread, std::execution, Trio, Kotlin, Swift, tokio, Qt and Slint do, the options for CppReflectUI with a measured probe, and a recommendation. |
| [visibility.md](visibility.md) | Work that nobody sees: what LVGL does for hidden, scrolled, covered and off-screen widgets (measured on v9.6.0 and the v10 pin), what other toolkits pause, and a model for what CppReflectUI pauses and what must go on. |
| [gcc-lto-pack-ice.md](gcc-lto-pack-ice.md) | Why GCC 16 crashes on CppReflectUI with `-flto`: a structured binding pack (GCC bug 123970), not reflection. The three-line repro, trunk status, two workarounds, the slice with full LTO against C, and a comment to add to the bug. |
| [gcc-constexpr-garbage.md](gcc-constexpr-garbage.md) | Why each font drawn in place adds 0.7 GB to the peak: garbage of constant evaluation that GCC collects only after a function definition. A reduced repro, the collection points in GCC's source, what it means for CppReflectUI, and a report the owner can file. |
| [gcc-darwin-contract-place.md](gcc-darwin-contract-place.md) | Why a violated contract names another function, file and line on macOS, or crashes while it prints: GCC 16.2 puts the record of a contract's place under an assembler-local label behind a weak definition. The reproducer of three small files, what the object files show, and what it means for reading a violation. |
| [gcc-coawait-in-while.md](gcc-coawait-in-while.md) | GCC 16.2 suspends for a `co_await` on the right of `&&` in a `while` condition even when the left side is false. The reproducer, and the form that avoids it. |
| [phone-link.md](phone-link.md) | The watch and the iPhone: what goes over Bluetooth, and our own service |
| [navigator.md](navigator.md) | A navigator with history: what the watch's own way back cost, how Compose, SwiftUI and Wear OS do it, and what was decided while `crui::navigator` was built |
| [watch-live-data.md](watch-live-data.md) | The watch on the board: Wi-Fi beside Bluetooth and its memory, the satellite receiver, the codec, Open-Meteo, map tiles |
| [watch-speech.md](watch-speech.md) | Speech on the watch's board: what Espressif's ESP-SR does with two microphones, what a wake word and spoken commands cost in RAM and processor, why transcription does not run on the chip, and Polish |
| [resource-visualisation.md](resource-visualisation.md) | Drawing where a firmware's memory goes: what the size tools draw, how well a part of a whole reads from each chart, and what the resource poster took from it |
| [agenda-now.md](agenda-now.md) | Where the time of day goes on the watch's agenda: what watches and calendars do about now, seven options for the round face with their costs, and the questions for the owner. |
| [installable-apps.md](installable-apps.md) | Apps and faces a device installs at run time: running code that was not linked in on the ESP32-S3, why native code cannot be contained there, WebAssembly, what a page needs from outside (measured), how Pebble, Flipper, Garmin and Wear OS do it, signed delivery, European rules, and what C++26 in GCC 16 gives |

## How each claim is marked

| Mark | Meaning |
|---|---|
| `source` | Someone read the primary source, or checked LVGL's code or ours. |
| `measured` | Our own measurement. The note says how. |
| `summary` | A search engine's summary of the linked page. The page itself was not read. |
| `recalled` | From memory. No source was found. Verify it before you rely on it. |

A date after the mark says when it was checked.

## Rules

1. Read the topic file before a web search.
2. Search only for what the notes do not answer, or for a `summary` or `recalled` claim that your work depends on.
3. Add each new finding to its topic file: the claim, what it means for CppReflectUI, the link, the mark and the date.
4. Raise a mark to `source` only after reading the source.
5. Correct a wrong claim in place, with the date. Git keeps the history.
6. A new topic gets a new file and a row in the table above.
7. Keep private data out: no account names, no prices agreed with a vendor, no user names.
