# The structured binding pack and LTO crash

GCC 16 crashes on CppReflectUI with `-flto` because of a C++26 structured binding pack, not because of reflection. It is a duplicate of [GCC bug 123970](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=123970), and trunk 17.0.0 of 2026-11-27 still crashes.

This note gives the three-line repro, why the writer stops, two workarounds with their sizes, and a comment the owner can add to the bug. Researched on 2026-11-28 against `main` at 51893ca. Marks follow [README.md](README.md).

A structured binding pack (`auto [...x] = t;`) in a function template stops GCC's LTO writer, with or without `-freflection`. Reflection is not the cause: the three lines below use none.

## The crash

| Fact | Mark |
|---|---|
| `examples/mcu/set_probe.cpp` and `examples/mcu/slice.cpp` compiled with `-flto` stop with "internal compiler error: tree code 'decltype_type' is not supported in LTO streams". Compiler: arm-none-eabi-g++ 16.2.0 (Homebrew), with the flags of the arm-m4 build. | `measured` 2026-11-28 |
| Without `-flto` both files compile. | `measured` 2026-11-28 |
| The crash comes with `-c`, when the object file is written. It does not wait for the link. | `measured` 2026-11-28 |
| `-O0`, `-O1`, `-Os`, `-O2`, `-fno-ipa-modref`, `-fno-strict-aliasing` and `-ffat-lto-objects` change nothing. | `measured` 2026-11-28 |
| The message says "during IPA pass: modref", even at `-O0` and with `-fno-ipa-modref`. That only names the last pass that ran. The backtrace in bug 123970 puts the crash in the LTO writer: `write_lto`, `produce_asm_for_decls`, `lto_output_tree`, `lto_write_tree`. | `source` 2026-11-28 |
| Homebrew's `g++-16` 16.2.0 for aarch64-apple-darwin crashes in the same way, so the ARM back end plays no part. | `measured` 2026-11-28 |

The command, one file, no CMake. `<lvgl>` is the LVGL v9.6.0 source tree that the build fetches.

```sh
arm-none-eabi-g++ -DLV_CONF_SKIP -DLV_LVGL_H_INCLUDE_SIMPLE -DLV_USE_SNAPSHOT=1 -Iinclude \
  -isystem <lvgl> -isystem <lvgl>/include --embed-dir=<lvgl> --embed-dir=<lvgl>/include \
  -mcpu=cortex-m4 -mthumb -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti \
  -Os -DNDEBUG -std=gnu++26 -freflection -flto -c examples/mcu/set_probe.cpp
```

```text
during IPA pass: modref
examples/mcu/set_probe.cpp:6:95: internal compiler error: tree code 'decltype_type' is not supported in LTO streams
```

## How it was reduced

No cvise or creduce was installed, so the file was cut down by hand, one file at a time, with the flags above. Marks: `measured` 2026-11-28.

| Step | Crashes | Compiles |
|---|---|---|
| What `arc.set({.value = v})` does | `apply_set_props<"arc", void>(o, {.value = v})` | making `set_props<"arc">` alone |
| One member of `set_props<"arc">` at a time | member 1, `adv_hittest`, of type `arg<strict<bool>>` | member 0, `id`, which applies nothing |
| The parts of `apply_member<"arc", 1>` | `const auto& [... x] = a.v;` and then the setter with `x...` | the same setter with `a.v.v0`; `bind_member` alone |
| Without CppReflectUI | a structured binding pack in a function template, of a plain struct or of one made by `define_aggregate` | the same without the pack: `auto [x] = t;` |

The smallest file that still crashes:

```cpp
struct S {};
template <class T> void f(T t) { auto [...x] = t; }
template void f(S);
```

```text
$ g++ -std=c++26 -flto -c t.cpp
t.cpp:3:19: internal compiler error: tree code 'decltype_type' is not supported in LTO streams
```

It needs no member, no use of the pack and no option except `-flto`. A pack that is used (`return (x + ...);`) crashes too, and so does `auto [y, ...x] = t;`. `-std=c++26 -freflection -flto -c`, the command line of the first report, gives the same error.

## Where it fails

Compiler Explorer runs `-std=c++26 -flto` on the three lines. Local compilers run the same file. Marks: `measured` 2026-11-28.

| Compiler | Where | Result |
|---|---|---|
| x86-64 gcc 15.1 and 15.2 (`g151`, `g152`) | Compiler Explorer | does not parse `[...x]`: packs came with GCC 16 |
| x86-64 gcc 16.1 (`g161`) | Compiler Explorer | crash |
| x86-64 gcc 16.2 (`g162`) | Compiler Explorer | crash; without `-flto` it compiles |
| x86-64 gcc trunk, 17.0.0 20261127, commit bc49f1e3701 (`gsnapshot`) | Compiler Explorer | crash; without `-flto` it compiles |
| ARM gcc 16.2.0, arm-unknown-eabi (`armug1620`) | Compiler Explorer | crash |
| ARM gcc trunk, 17.0.0 20261127 (`armgtrunk`) | Compiler Explorer | crash |
| ARM64 gcc 16.2.0 (`arm64g1620`) | Compiler Explorer | crash |
| arm-none-eabi-g++ 16.2.0, Homebrew | local | crash |
| g++-16 16.2.0, aarch64-apple-darwin25, Homebrew | local | crash |

Trunk of 2026-11-27 is not fixed.

## Why the writer stops

| Fact | Mark |
|---|---|
| `DECLTYPE_TYPE` and `TYPE_PACK_EXPANSION` are trees of GCC's C++ front end. The LTO writer knows only the trees that every language shares, and stops at any other. | `source` 2026-11-28: the message, and comment 1 of bug 123970 |
| Inside a template, GCC gives the pack of a structured binding the type `decltype(x)...`: a `TYPE_PACK_EXPANSION` whose pattern is a `DECLTYPE_TYPE`. The mangling error of bug 124510 spells it `decltype (j)... j`. | `source` 2026-11-28 |
| When the template is instantiated, the pack becomes its elements, written as the variable's value expression. The variable for the pack stays in the function's block, and its type is not replaced. | `source` 2026-11-28: comment 1 of bug 123970 shows `var_decl ids` with that type, reached from the `BLOCK` |
| Our dumps show the same. `-fdump-tree-gimple` and `-fdump-tree-optimized` of the three lines keep `<<< Unknown tree: type_pack_expansion >>> x [value-expr: {D.4323, 0}];` in the function body. | `measured` 2026-11-28 |
| Without `-flto` the code generator reads only the elements. Nothing reads the type of the pack variable, so the file compiles, and the slice built that way runs in QEMU and prints `ok`. | `measured` 2026-11-28 (the run: variant `base` of the size A/B) |
| A GCC maintainer wrote in bug 123970 that the variable may be worth keeping for debug information and should be dropped after that. No patch is attached. | `source` 2026-11-28 |

### Where CppReflectUI has a pack

| Place | Runs | Mark |
|---|---|---|
| `include/crui/props.hpp`, `apply_member`, the handler branch: `const auto& [... x] = a.v;` | at run time | `source` 2026-11-28 |
| `include/crui/props.hpp`, `apply_member`, the setter branch | at run time | `source` 2026-11-28 |
| `include/crui/style.hpp`, `set_style_value` | at run time | `source` 2026-11-28 |
| `include/crui/style.hpp`, `long_form_value` | `consteval`: a pack in a `consteval` function template compiles with `-flto` (three-line check, `g++-16` and `arm-none-eabi-g++`) | `measured` 2026-11-28 |

`view.set()`, the mount of a tree and the local styles all reach `apply_member` or `set_style_value`. So in practice every file with a widget hits the crash. `tests/`, `examples/` and `tools/` hold no other pack.

## What GCC knows

The searches: "decltype_type LTO", "not supported in LTO streams", "structured binding pack lto", "type_pack_expansion LTO streams", on the GCC Bugzilla, read only. Marks: `source` 2026-11-28.

| Bug | State on 2026-11-28 | What it says |
|---|---|---|
| [123970](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=123970) | NEW, unassigned, no target milestone. Keywords c++26, ice-on-valid-code, lto. "Known to fail" is empty. | Filed 2026-02-04 by a GCC maintainer, from libstdc++'s own test `ext/iotaarray.cc`. Reduced to a pack in a function template. Comment 6 has a second reduction. |
| [124510](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=124510) | duplicate of 123970 | A static pack: a mangling conflict, and the same crash without the `requires` clause. |
| [124511](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=124511) | duplicate of 123970 | "pack structured binding does not work with lto" |
| [124783](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=124783) | duplicate of 123970 | "ICE: c++26 pack expansion w/ LTO crashes" |
| [127304](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=127304) | duplicate of 123970, filed against 16.2.0 | "std::simd with -flto causes ICE": libstdc++'s own `std::simd` hits it. |
| [125282](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=125282) | NEW | A pack named on the right of its own binding. Another bug. |

Our crash is a duplicate of 123970. A new report would be closed as one. The owner can add a comment to 123970: the text is below.

## Workarounds

| Workaround | Result | Mark |
|---|---|---|
| **A. LTO for LVGL only.** `-flto` on the C files and on the link, not on the C++ files. CMake: `-DCMAKE_C_FLAGS_MINSIZEREL="-Os -DNDEBUG -flto" -DCMAKE_EXE_LINKER_FLAGS_MINSIZEREL="-flto -Os"`. A file that gets `-flto` from shared flags can take `-fno-lto` after it: GCC then writes a plain object. | The slice: 268,548 B flash and 4,144 B data, against 279,500 and 4,224 without any LTO. LVGL's own LTO saves 10,952 B. | `measured` 2026-11-28, variants `lto-c` and `base` of the size A/B; `-fno-lto` after `-flto` checked on the three lines |
| **B. No pack in the library.** The three run-time places expand the members of the values struct through an index sequence and reflection (appendix). Then every file can take `-flto`. | `set_probe.cpp` and `slice.cpp` compile with `-flto -c`. Without LTO, B costs nothing: the linked slice stays at 279,500 B flash on the headers of 03496b8, and at 279,840 on 51893ca. With full LTO the slice is 238,192 B flash and 544 B data (below). Every ELF runs in QEMU and prints the same lines, `ok` last. | `measured` 2026-11-28, scratch copy of `include/`, nothing in the branch changed |
| **C. Wait for GCC.** | No fix on trunk of 2026-11-27, and nobody is assigned. | `source` 2026-11-28 |

### Full LTO with B, against C

One manual link, with the objects of the size A/B read only. The slice was compiled from 03496b8 with B and `-flto`, with the CMake flags of the A/B and paths mapped to its tree (`-ffile-prefix-map`), so it is like for like with variant `lto-c`.

| Program | Flash (B) | Data (B) | Mark |
|---|---|---|---|
| C, every file with LTO (variant `lto-c`) | 232,324 | 104 | `measured` 2026-11-28 |
| the same C, linked again by hand | 232,324 | 104 | `measured` 2026-11-28: byte for byte the ELF of `lto-c`, so the manual link matches CMake's |
| CppReflectUI, LTO for LVGL only (A, variant `lto-c`) | 268,548 | 4,144 | `measured` 2026-11-28 |
| CppReflectUI with B, every file with LTO | 238,192 | 544 | `measured` 2026-11-28 |

LTO of the C++ file saves 30,356 B of flash and 3,600 B of data on top of A. CppReflectUI with B and full LTO still trails C with full LTO by 5,868 B of flash (2.5 %) and 440 B of data.

These are the plain slice and the default flags. The size A/B's best variant (`set<"value">`, contracts ignored, `-ffile-prefix-map`, LVGL LTO) reached 235,024 B without LTO of the C++ file. B with full LTO on top of that variant was not built.

Against C:

| Workaround | Beats, matches or trails C | Why |
|---|---|---|
| A | trails, by 36,224 B flash | The C program gets LTO of every file, CppReflectUI only of LVGL. |
| B | trails, by 5,868 B flash and 440 B data | CppReflectUI gets the same build options as C. The rest of the gap is CppReflectUI's own code. |
| C | trails as A | Nothing changes until GCC ships a fix. |

### Forms of B to avoid

The first two forms of B cost more. Text of the objects, compiled with the one-file command above:

| Form | Text of `set_probe.o`, `slice.o` (not LTO) | Mark |
|---|---|---|
| the pack, as on `main` | 28,468, 31,637 | `measured` 2026-11-28 |
| a lambda that takes `x...` at each place | 29,486, 32,571: GCC inlined less | `measured` 2026-11-28 |
| the same, every helper `[[gnu::always_inline]]` | 28,966, 32,143: `set_style_value` was still left out of line | `measured` 2026-11-28 |
| lambdas in `props.hpp`, a plain helper in `style.hpp` (the appendix) | 28,460, 31,621 | `measured` 2026-11-28 |

A lambda that names the local `constexpr auto target` (a `std::meta::info`) made the helper an immediate function: "call to consteval function `with_values<...>`". The lambdas name `targets<W>[I]` instead.

Not checked with B: the test suite, the host builds, the other examples, the compile time.

## To add to bug 123970

No new report: ours is a duplicate. Our repro adds three things to the bug: a smaller testcase, the arm-none-eabi target, and trunk of 2026-11-27. The owner can post the comment below and set "Known to fail" to 16.1.0, 16.2.0, 17.0.

GCC's policy allows tools like ours for research and bug reports, and declines patches derived from them ([compile-diagnosis.md](compile-diagnosis.md), "What was reported to GCC"). The comment holds no patch. The owner posts it from their own account and owns it.

```text
Still fails on trunk 17.0.0 20261127 (bc49f1e3701), x86_64 and arm, and on
16.1.0 and 16.2.0, also for arm-none-eabi. A smaller testcase: no member,
no use of the pack, no option but -flto.

  struct S {};
  template <class T> void f(T t) { auto [...x] = t; }
  template void f(S);

$ g++ -std=c++26 -flto -c t.C
t.C:3:19: internal compiler error: tree code 'decltype_type' is not
supported in LTO streams
```

## Not yet known

- What B with full LTO gives on the best variant of the size A/B, and whether the 5,868 B left against C is CppReflectUI's own code or a cost of B under LTO. Without LTO, B costs nothing.
- Whether workaround B keeps every test green. Only two files were compiled, and the slice run in QEMU.

## Appendix: workaround B

A scratch copy of `include/` at 51893ca. The same diff applies to 03496b8 with no rejects; the full LTO link used that. Nothing in this branch changes `include/`.

```diff
--- include/crui/props.hpp
+++ include/crui/props.hpp
@@ -845,15 +845,13 @@
   } else if constexpr (style_value<A>) {
     apply_style_local(o, a, selector_of<target>());
   } else if constexpr (std::meta::is_enumerator(target)) {
-    const auto& [... x] = a.v;
-    add_handler(o, [:target:], x...);
+    with_values(a.v, [&] [[gnu::always_inline]] (const auto&... x) { add_handler(o, [:targets<W>[I]:], x...); });
   } else {
     if (a.bound != nullptr) {
       bind_member<W, I>(o, a);
       return;
     }
-    const auto& [... x] = a.v;
-    set_property<W, target, Constant>(o, lower(x)...);
+    with_values(a.v, [&] [[gnu::always_inline]] (const auto&... x) { set_property<W, targets<W>[I], Constant>(o, lower(x)...); });
   }
 }
 
--- include/crui/style.hpp
+++ include/crui/style.hpp
@@ -247,6 +247,13 @@
   const lv_font_t* (*resolve)(const void* font);
 };
 
+// Calls a style setter with the values of v, lowered, and the selector.
+template <class V, class Setter, std::size_t... K>
+[[gnu::always_inline]] inline void call_with_values(lv_obj_t* o, const V& v, Setter setter, lv_style_selector_t selector,
+                                                    std::index_sequence<K...>) {
+  setter(o, lower(value_at<K>(v))..., selector);
+}
+
 // Calls a style setter with the value of one member: what it holds, or the font it follows.
 template <class A, class Setter>
 void set_style_value(lv_obj_t* o, const A& a, Setter setter, lv_style_selector_t selector) {
@@ -255,8 +262,7 @@
       return setter(o, static_cast<const font_resolver*>(a.bound)->resolve(a.bound), selector);
     }
   }
-  const auto& [... x] = a.v;
-  setter(o, lower(x)..., selector);
+  call_with_values(o, a.v, setter, selector, std::make_index_sequence<value_members<decltype(a.v)>.size()>{});
 }
 
 // True when at least one property of the style is set, not counting its layers.
--- include/crui/values.hpp
+++ include/crui/values.hpp
@@ -538,6 +538,27 @@
 template <class... Ts>
 using values = typename values_of<lowered<Ts>...>::type;
 
+// The members of a values struct, in order.
+template <class V>
+inline constexpr auto value_members =
+    std::define_static_array(std::meta::nonstatic_data_members_of(^^V, std::meta::access_context::unchecked()));
+
+// Member K of the values struct v.
+template <std::size_t K, class V>
+[[gnu::always_inline]] constexpr const auto& value_at(const V& v) {
+  constexpr auto m = value_members<V>[K];
+  return v.[:m:];
+}
+
+// Calls f with every member of the values struct v: what `const auto& [... x] = v` does, without
+// a structured binding pack, which GCC 16 cannot stream with -flto (GCC PR 123970).
+template <class V, class F>
+[[gnu::always_inline]] constexpr decltype(auto) with_values(const V& v, F&& f) {
+  return [&]<std::size_t... K> [[gnu::always_inline]] (std::index_sequence<K...>) -> decltype(auto) {
+    return std::forward<F>(f)(value_at<K>(v)...);
+  }(std::make_index_sequence<value_members<V>.size()>{});
+}
+
 }  // namespace detail
```
