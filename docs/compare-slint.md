# CppReflectUI and Slint

Choosing between CppReflectUI and Slint for a device screen: what each costs, how you write it, where it runs, what CppReflectUI lacks, and when to choose Slint.

Slint is a declarative UI toolkit with its own markup language and several host languages. CppReflectUI is a C++26 library over LVGL. Both aim at devices, from a microcontroller up.

## At a glance

| | Slint | CppReflectUI |
|---|---|---|
| Licence | Three: the Royalty-free licence for proprietary desktop, mobile and web applications; GPLv3 for open source, embedded included; a commercial licence for proprietary embedded work | MIT, and LVGL under it is MIT |
| Cost | The royalty-free licence is free but "does not permit the use of the Software within Embedded Systems" and asks for an attribution. The pricing page's FAQ mentions "a one-time royalty fee from $1.00 per device" for embedded. Subscription prices were not in the text read | No fee per device or per developer |
| Language | `.slint` files for the UI, and Rust, C++, JavaScript (beta) or Python (beta) for the logic | C++26 for both |
| Tooling | A Visual Studio Code extension with live preview, SlintPad in the browser, a Figma plugin | Any editor; clangd completes through stubs of the API; an agent can read the pages and the compiler's messages; no visual designer or live preview yet |
| Targets | Desktop, web through WebAssembly, Android, iOS, embedded Linux, and microcontrollers: STM32H7, i.MX RT1170, Renesas RA, ESP32-S3 and C3, RP2040, Traveo-II | Linux on the host, an Arm Cortex-M4 in QEMU, and the browser (experimental) |
| Renderers | Software, femtovg (OpenGL ES 2.0), Skia | LVGL's |
| Compiler | The host language's | GCC 16.2 or newer only |
| Maturity | Version 1.19.1 on 24 November 2026 | Version 0.x, a public preview |

The Slint cells come from [its README](https://github.com/slint-ui/slint), [FAQ](https://github.com/slint-ui/slint/blob/master/FAQ.md), [Royalty-free licence](https://github.com/slint-ui/slint/blob/master/LICENSES/LicenseRef-Slint-Royalty-free-2.0.md), [pricing page](https://slint.dev/pricing.html), [supported boards](https://slint.dev/supported-boards.html) and [releases](https://github.com/slint-ui/slint/releases), read on 2026-11-30. The commercial licence text was not read: check it, and the price, before you decide.

## How a screen is written

A Slint screen is a component in a `.slint` file, compiled by Slint's own compiler, and the host language fills its properties and callbacks. A CppReflectUI screen is a `constexpr` C++ value in the same file as its logic, checked by the C++ compiler. [Coming from Slint](from-slint.md) maps each concept, and the [printer port](port-slint-printer.md) rebuilds Slint's own printer demo, page by page, with a test that compares every page with a picture.

## What CppReflectUI lacks

- **A live preview and a design import.** Slint has a live preview and a Figma plugin. CppReflectUI has [both on the roadmap](https://cppreflectui.github.io/status.html#roadmap), as a live preview and design tools through agents.
- **More host languages.** Slint offers Rust, C++, JavaScript and Python. CppReflectUI is C++26.
- **Other renderers and platforms.** Slint runs on mobile and desktop with its own renderers. CppReflectUI draws with LVGL, runs on a desktop only as a development host, and has no phone target.
- **A broad compiler choice.** GCC 16.2 or newer, for C++26 reflection.
- **Components, translations and a recycling list.** Slint's `component`, `@children` and `@tr` have no full counterpart yet: see [Coming from Slint](from-slint.md).
- **Proven hardware and a stable API.** One board has been tried, an [ESP32-S3 with a round touch display](targets.md#a-real-board); the Cortex-M4 slice runs in an emulator only, and this is version 0.x.
- **A vendor with paid support.** Slint sells commercial licences; CppReflectUI has [a funding and support path](contributing.md).

## When to choose Slint

- You want a separate UI language and a live preview, with designers working beside developers.
- Your logic is in Rust, JavaScript or Python.
- You target desktop, mobile or the web as well as devices.
- You need a stable release now, and accept the commercial licence for embedded use.

## When to choose CppReflectUI

- You build the screen of a device on LVGL, and write C++.
- You want MIT for the whole stack, with no per-device royalty and no attribution obligation.
- You want one language for screen and logic, with the compiler refusing a wrong property, unit, id or token.
- You want the design system to be a standard token file that the code reads directly.
- An agent writes or ports the screens ([Building UIs with agents](agents.md)).

## Sources

The Slint facts are quoted from the pages above and recorded with their links in [the research notes](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/example-ports.md), read on 2026-11-30.
