# CppReflectUI and TouchGFX, emWin and Embedded Wizard

Choosing between CppReflectUI and the three UI tools that microcontroller teams meet most: TouchGFX, SEGGER emWin and Embedded Wizard. What each costs, how you write it, where it runs, what CppReflectUI lacks, and when to choose one of them.

All three come with a designer that generates code. CppReflectUI has no designer: you write the screen as C++. That is the first thing to weigh.

## At a glance

| | TouchGFX | SEGGER emWin | Embedded Wizard | CppReflectUI |
|---|---|---|---|---|
| Licence and cost | Not read: ST's pages timed out. An earlier note says ST's licence ties it to ST hardware (`summary`). Read the terms before you decide | A one-time payment, royalty-free, six months of updates included, no subscription. "A free commercial license may be used to develop applications for certain devices from a silicon vendor". Non-commercial use is under SEGGER's Friendly License | Studio is free for small projects; generating source code is not possible above the limit. Commercial Studio is 199 euro a month or 1990 euro a year; a perpetual licence is a one-time payment on request. Community platform packages are free for open source, and ask that you disclose your source if you distribute a product | MIT, and LVGL under it is MIT. No fee per device or per developer |
| Language | A C++ framework, with a Designer that generates code | The page names no language | Its own language, Chora, in Studio; Studio "generates ANSI-C code" | C++26 |
| Designer | TouchGFX Designer, a GUI builder, and a Generator that is a STM32CubeMX plugin | AppWizard, a GUI builder | Embedded Wizard Studio | None; the screen is code |
| Targets | "optimized for STM32 microcontrollers" | "any platform, from low-end microcontrollers to high-end processors" | STMicroelectronics, NXP, Renesas, Microchip, Texas Instruments and Infineon chips; Android, Raspberry Pi and WebAssembly | Linux on the host, an Arm Cortex-M4 in QEMU, the browser (experimental) |
| Source | The open repository is a public archive, read-only since 16 June 2025 | Not stated on the page read | Generated C code | Open, MIT |
| Compiler | Not read | Not stated | An ANSI-C compiler for the generated code | GCC 16.2 or newer only |

The facts come from [TouchGFX's documentation](https://support.touchgfx.com/docs/introduction/what-is-touchgfx), [its open repository](https://github.com/touchgfx/touchgfx-open-repository), [SEGGER's emWin page](https://www.segger.com/products/user-interface/emwin/), and Embedded Wizard's pages for [Studio](https://www.embedded-wizard.de/products/studio/) and [platform packages](https://www.embedded-wizard.de/products/platform-packages/), read on 2026-11-30. What the pages did not state is marked above, not guessed.

## How a screen is written

In each of the three, a person lays out screens in a designer, and the tool writes code that the product compiles. In CppReflectUI the screen is the code: a `constexpr` tree that the C++ compiler checks. [Coming from TouchGFX](from-touchgfx.md) maps the concepts of TouchGFX, and its Model, View and Presenter, to CppReflectUI. emWin and Embedded Wizard have no page of their own yet; the concepts match in kind (screens, a state, timers, animation).

## What CppReflectUI lacks

- **A designer.** TouchGFX Designer, AppWizard and Embedded Wizard Studio let a designer lay out screens without code. CppReflectUI has none, and none is planned. Token files open in design tools ([Design tokens](tokens.md)), and a [live preview](https://cppreflectui.github.io/status.html#roadmap) is on the roadmap.
- **Vendor-tuned graphics.** TouchGFX is optimised for STM32. CppReflectUI draws through LVGL, and has not been tried on an STM32.
- **Proven hardware.** One board has been tried: the watch runs on an [ESP32-S3 with a round touch display](targets.md#a-real-board). The Cortex-M4 slice runs in QEMU only, where the nightly run fails when its flash, RAM or heap grows.
- **A broad compiler choice.** GCC 16.2 or newer, for C++26 reflection. A generated-C tool such as Embedded Wizard needs only a C compiler.
- **A vendor.** SEGGER and TARA Systems sell licences and support. CppReflectUI has [a funding and support path](contributing.md).
- **A stable API.** Version 0.x.

## When to choose one of them

- **TouchGFX**, when your product is on STM32 and you want ST's designer and tooling. Read its licence terms first.
- **emWin**, when you want a one-time, royalty-free licence from a vendor, a wide choice of targets, and a GUI builder; or when your silicon vendor's free licence covers your part.
- **Embedded Wizard**, when you want to generate plain C from a designer and your team's tool is a subscription or a perpetual licence.

## When to choose CppReflectUI

- You write the screen as code, in C++, and want the compiler to refuse a wrong property, unit, id or token.
- You want one open licence (MIT) for the whole stack, with no per-device or per-seat fee and no source-disclosure obligation.
- You build on LVGL, or want to.
- Your design system is a Design Tokens Format file, and your agents write or port the screens ([Building UIs with agents](agents.md)).

## Sources

The facts are quoted from the pages above and recorded with their links in [the research notes](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/example-ports.md), read on 2026-11-30. TouchGFX's licence text and Designer platforms, emWin's language and price list, and Embedded Wizard's GPU support were not found.
