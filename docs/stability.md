# Stability and versions

What may change between two releases of CppReflectUI, and what the project promises from 1.0.

## Today: a preview

CppReflectUI is at 0.2.0, a public preview. A name, a signature or a file form can change in any release.

- Every change of a public name is in the [changelog](https://github.com/CppReflectUI/CppReflectUI/blob/main/CHANGELOG.md), with the new name beside the old one.
- A release that breaks a program raises the second number: 0.2.0 followed 0.1.0 because names changed.
- No old name is kept as an alias before 1.0.
- A program that needs a fixed state fetches a release tag, such as `v0.2.0`, and not `main`.

## What 1.0 needs

The [roadmap](https://cppreflectui.github.io/status.html#roadmap-1-0) lists every item of the milestone 1.0. In short: an application of product grade on a real board, a size budget, input without a touch screen, memory that a program can bound, components, lists that keep only the rows that fit, translations, and a package that a build can pin.

1.0 is released when each of them is done. It has no date.

## From 1.0: the promise

- A public name is removed only after one minor release in which it is marked `[[deprecated]]`, with a message that names its replacement.
- A patch release (1.0.1) changes no public name and no file form.
- A minor release (1.1.0) adds names and may deprecate some. A program that compiled without a deprecation warning keeps compiling.
- A major release (2.0.0) may remove what was deprecated.
- A public name is one that [Which header](which-header.md) lists, written from [headers.json](https://github.com/CppReflectUI/CppReflectUI/blob/main/docs/reference/headers.json). Everything in `crui::detail` is private and can change in any release.

## What the promise does not cover

- **The compiler.** CppReflectUI needs GCC 16.2 or newer. A newer GCC can refuse code that an older one took.
- **LVGL.** CppReflectUI follows LVGL's releases. The v10 line is a pinned commit until LVGL releases it.
- **The text of a compile error.** A message can get clearer in any release.
- **Size and compile time.** They are measured every night and guarded against a rise, and they are no part of the interface.
- **Parts marked experimental** on the [status page](https://cppreflectui.github.io/status.html), such as the browser target.
