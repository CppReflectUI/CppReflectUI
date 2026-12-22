# CppReflectUI and Qt

Choosing between CppReflectUI and Qt Quick or Qt for MCUs for a device screen: what each costs, how you write it, where it runs, what CppReflectUI lacks, and when to choose Qt.

Qt is a large, mature UI toolkit with a visual designer and a vendor behind it. CppReflectUI is a young C++ library over LVGL. The honest answer to "which one" depends on your target, your licence budget and your compiler.

## At a glance

| | Qt Quick (Qt 6) | Qt Quick for MCUs | CppReflectUI |
|---|---|---|---|
| Licence | LGPLv3, GPL, or a commercial licence. Some modules are GPLv3 only, among them Qt Quick 3D | Two commercial licences, Qt for Device Creation Professional and Enterprise | MIT, and LVGL under it is MIT |
| Cost | Free under the LGPL, with its obligations. A commercial licence is priced by Qt | A commercial licence; an evaluation licence does not allow distributing devices. The price is on qt.io/pricing, which this page did not read | No fee per device or per developer |
| Language | QML, with C++ for logic | A subset of QML, with C++ for logic. "Qt Quick Ultralite does not provide full JavaScript runtime" | C++26, with no second language |
| Tooling | Qt Creator, Qt Design Studio | The same, with subsets of components for MCUs | Any editor; clangd completes through stubs of the API; no visual designer |
| Targets | Desktop, mobile and embedded devices with a graphics API: OpenGL ES, Vulkan, Metal or Direct 3D 11 | Boards such as NXP i.MX RT, Renesas RH850 and RA, STM32H7 and Infineon TRAVEO; "any modern microcontroller that is capable of driving a display" | Linux on the host, an Arm Cortex-M4 in QEMU, and the browser (experimental); LVGL's own targets in principle |
| Compiler | The platform's usual compilers | GNU Arm GCC and IAR, among others | GCC 16.2 or newer only |
| Maturity | Years of releases | Version 2.12.3 documented | Version 0.x, a public preview: names can still change |

The Qt cells come from Qt's own documentation, read on 2026-11-30: [licensing](https://doc.qt.io/qt-6/licensing.html), [Qt Quick](https://doc.qt.io/qt-6/qtquick-index.html), [Qt for MCUs licensing](https://doc.qt.io/QtForMCUs/qtul-licensing.html), [supported platforms](https://doc.qt.io/QtForMCUs/qtul-supported-platforms.html) and [the JavaScript environment](https://doc.qt.io/QtForMCUs/qtul-javascript-environment.html). Qt's price and royalty terms were not found on those pages.

## How a screen is written

A Qt screen is a QML document that a runtime reads. A CppReflectUI screen is one `constexpr` C++ value that the compiler checks: a wrong property, unit, id or design token is a compile error that names the fix. [Coming from Qt Quick](from-qt.md) maps each concept, and the [treadmill port](port-lvgl-examples.md) shows a whole Qt Design Studio demo rebuilt.

Qt for MCUs says that "the QML layer is intended only for visual presentation" and that business logic "should be done in C++". In CppReflectUI the logic and the screen are one language, and a typed state is what a widget follows.

## What CppReflectUI lacks

- **A visual designer.** Qt Design Studio lays out screens by dragging. CppReflectUI has none, and none is planned: the [live preview and design-tool adapters](https://cppreflectui.github.io/status.html#roadmap) are on the roadmap instead. Token files open in design tools ([Design tokens](tokens.md)).
- **A broad compiler choice.** It builds with GCC 16.2 or newer, because it uses C++26 reflection. Qt builds with the compilers your platform already has.
- **A stable API.** Version 0.x.
- **Desktop and mobile applications.** The target is a device screen over LVGL. LVGL draws what it draws; CppReflectUI adds no renderer, 3D or shaders of its own.
- **Components, translations and a recycling list.** A part with its own state and slots, `qsTr`, and a `ListView` that reuses its rows are on the [roadmap](https://cppreflectui.github.io/status.html#roadmap).
- **Proven hardware.** One board has been tried: the watch runs on an [ESP32-S3 with a round touch display](targets.md#a-real-board). The Cortex-M4 slice runs in an emulator only.
- **A vendor.** Qt sells licences, support and training. CppReflectUI has a [funding and support path](contributing.md), and one author.

## When to choose Qt

- You build desktop or mobile applications, or a device with a GPU and a rich interface.
- You want a visual designer in the team's workflow.
- You need a vendor's commercial support and an established ecosystem.
- Your compiler is not GCC 16.2 or newer.
- You need a stable API now.

## When to choose CppReflectUI

- You build the screen of a device on LVGL, from a microcontroller up, and you write C++.
- You want no licence fee per device or per developer, and an MIT toolchain: GCC, CMake and Ninja.
- You want the compiler, not a runtime, to refuse a wrong property, unit, id or token.
- Your design system is a Design Tokens Format file that design tools open, and the code should read it as it is.
- An AI agent writes or ports the screens: the pages, the compile errors and the MCP server are made for it ([Building UIs with agents](agents.md)).

## Sources

The Qt facts are quoted from the pages above and recorded with their links in [the research notes](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/research/example-ports.md), read on 2026-11-30. CppReflectUI's own facts are on the [status page](https://cppreflectui.github.io/status.html).
