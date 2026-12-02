# The memory of fonts drawn in place: constant-evaluation garbage that GCC does not collect

Each font drawn in place adds about 0.7 GB to the peak memory of a file ([compile-time.md](compile-time.md), "Peak memory of fonts drawn in place"). Nothing holds that memory: it is garbage of GCC's constant evaluator, in GCC's garbage-collected heap. GCC's C++ front end collects only after a function definition and at the end of the file, never after a variable at namespace scope. So the garbage of every font defined one after another stays until the next function definition, or until the end of the file. With `-fsyntax-only`, only the definition of a function template collects.

This note gives a reduced repro without CppReflectUI, the collection points in GCC's source, what it means for CppReflectUI, and a text the owner can file. Researched on 2026-11-28 with Homebrew GCC 16.2.0 (aarch64-apple-darwin) against `main` at fcd7e7b, time-boxed to two hours. Marks follow [README.md](README.md).

## What was measured

Peak resident memory from `/usr/bin/time -l` on a Mac. GC at every chance means `--param=ggc-min-expand=0 --param=ggc-min-heapsize=0`.

| Fact | Mark |
|---|---|
| The memory is GCC's garbage-collected heap, not `malloc`. `vmmap --summary` of `cc1plus` near the end of a compile with two fonts in place: 1.5 GB physical footprint, of which the malloc zones hold 22 MB. GCC's GC heap (`ggc-page.cc`) takes its pages with `mmap`. | `measured` 2026-11-28 |
| `-fmem-report` shows 5 MB of GC memory still allocated at the end of the reduced repro below, against a peak of 342 MB. | `measured` 2026-11-28 |
| Two fonts in place, `-c`: 1.78 GB. The same two fonts with one function definition between them: 1.05 GB, the same as one font (1.02 GB). | `measured` 2026-11-28 |
| The earlier finding "GC at every chance frees none of it, so it is reachable" was measured with `-fsyntax-only`, which has no collection point between the fonts (below). The memory is not reachable: under `-c`, a function between the evaluations frees it. | `measured` 2026-11-28 |
| An evaluation does not copy the embedded file it reads. 400 evaluations that read 16 bytes each of a 103 KB `#embed` array through a pointer: 144 MB, the same as one evaluation. | `measured` 2026-11-28 |
| The garbage grows with the work of an evaluation, not with what it keeps. An evaluation of 20,480 `float` stores into a heap array leaves about 8 MB of garbage, about 400 bytes for each store. The same loop on `int` leaves about half of that. Which trees make up the 400 bytes was not measured. | `measured` 2026-11-28; the composition `unmeasured` |

## The reduced repro

No CppReflectUI, no reflection, `-std=c++26` only. Forty variables at namespace scope, each the result of one constant evaluation that does float work on a heap array:

```cpp
// Each value<K> is one constant evaluation: float work on a heap array, one int kept.
consteval int work(int k) {
  float* cells = new float[256]();
  for (int r = 0; r < 80; ++r)
    for (int i = 0; i < 256; ++i) cells[i] = cells[i] * 0.5f + static_cast<float>(i + k + r) * 0.25f;
  const int out = static_cast<int>(cells[k % 256]);
  delete[] cells;
  return out;
}
template <int K>
inline constexpr int value = work(K);

constexpr int v0 = value<0>;
constexpr int v1 = value<1>;
// ... v2 to v39 the same
int main() { return v0; }
```

File `b` puts `int fK() { return vK; }` after each variable. File `c` puts `template <class T> int tK() { return vK; }` after each variable. A Python line writes the three (`k` from 0 to 39).

| File | `-fsyntax-only` | `-fsyntax-only`, GC at every chance | `-c` | `-c`, GC at every chance |
|---|---:|---:|---:|---:|
| a: variables only | 342 MB | 342 MB | 346 MB | 345 MB |
| b: a function after each | 342 MB | 342 MB | 299 MB | 35 MB |
| c: a function template after each | 294 MB | 31 MB | 298 MB | 35 MB |

All `measured` 2026-11-28. 10, 40 and 160 variables of file a: 103, 343 and 1,299 MB, linear in the number of evaluations, the same whether the evaluations are 40 variables or one evaluation that sums 40 variable templates.

## Where GCC collects

`grep ggc_collect` over GCC trunk of 2026-11-28 (`gcc/cgraphunit.cc`, `gcc/cp/*.cc`). `source` 2026-11-28.

| Place | When it collects |
|---|---|
| `cp/semantics.cc` 5727, `expand_or_defer_fn_1` | After the body of a function template, at function depth 0. A comment there: "Normally, collection only occurs in rest_of_compilation. So, if we don't collect here, we never collect junk generated during the processing of templates until we hit a non-template function." |
| `cp/semantics.cc` 5788, the same function | With `flag_syntax_only` it returns before `cgraph_node::finalize_function`, so a non-template function does not collect under `-fsyntax-only`. |
| `cgraphunit.cc` 510, `cgraph_node::finalize_function` | After a non-template function definition, unless the caller passes `no_collect` (a nested function). |
| `cgraphunit.cc` 1448 and 1923 | In `analyze_functions` and when a function is expanded: after the front end. |
| `cp/decl2.cc` 5894, `c_parse_final_cleanups` | At the end of the file, in the loop that instantiates pending templates. |
| `cp/constexpr.cc`, `cp/parser.cc`, `cp/pt.cc`, `cp/decl.cc` | None. A variable at namespace scope (`varpool_node::finalize_decl`) is no collection point, and neither is a constant evaluation. |

So the garbage of a constant evaluation in the initializer of a namespace-scope variable stays until the next function definition, and under `-fsyntax-only` until the next function template.

## What it means for CppReflectUI

- A font drawn in place is one namespace-scope variable whose initializer runs about 200 nested evaluations (a glyph, a kerning row, the bitmap), each opening the TrueType file again. Their garbage is about 0.7 GB, and nothing collects it before the next font. `reasoned`, from the two tables.
- One font per file (`crui::font_of`, [compile-time.md](compile-time.md)) bounds the peak, as it does today.
- In one file, a function definition between two fonts drawn in place frees the first font's garbage in a real build (`-c`). The 0.7 GB of one font's own evaluation stays: no collection point exists inside a constant evaluation. CppReflectUI cannot insert such a point from a header: the font is the user's variable. `reasoned`
- A test of peak memory must compile with `-c`, not `-fsyntax-only`: `-fsyntax-only` removes most of GCC's collection points and measures a larger peak than a build has.
- Less garbage for each step of the rasteriser (fewer float stores, integer coverage) would lower the 0.7 GB itself. That is CppReflectUI's lever and was not tried here.

## Can CppReflectUI give GCC a collection point?

Looked for on 2026-11-28, one more hour: a collection point that CppReflectUI makes for each font drawn in place, with nothing written by the user. All `measured` with `-c` and GC at every chance, on the reduced repro of 40 evaluations (346 MB without a collection point, 35 MB with a function definition after each).

| What the library could do | Peak | Why it does not collect |
|---|---:|---|
| The evaluation inside a `constexpr` function template, instantiated where it is called | 345 MB | A function needed in a constant evaluation is instantiated inside that evaluation, where GCC does not collect. |
| A lambda in a default argument of the draw (called, or passed as a pointer) | 346 to 347 MB | The lambda's body is a function nested in an expression: `finalize_function` gets `no_collect`. |
| A lambda in the evaluation's own body | 346 MB | The same. |
| A lambda, or a `static_assert` of one, in the user's declaration | 346 MB | The same: only a definition at namespace scope collects. |
| The object as a `const` (not `constexpr`) variable template, its address taken, and a function template named beside it, so that their instantiations alternate at the end of the file | 346 to 347 MB | GCC instantiates the variable where it is named and evaluates its initializer then: a consteval call must be constant. The function template is instantiated at the end of the file, after all the garbage. |
| A function template named in the draw, odr-used | 347 MB | The same: function templates are instantiated at the end of the file. |

So with GCC 16.2 only a definition that the user writes at namespace scope collects: a non-template function under `-c`, a function template also under `-fsyntax-only`. Nothing a header does at the place of the font makes one. `reasoned` from the table and the collection points above.

The user's side does work. Fonts drawn in place with `crui::font<barlow_ttf>(n * px)`, 12 px upward, ASCII, in one file, `-c`, GCC's default GC parameters:

| Fonts drawn in place | Peak | With `[[maybe_unused]] int point_k() { return k; }` after each |
|---|---:|---:|
| 3 | 2.21 GB | 0.98 GB |
| 10 | 4.45 GB | 0.98 GB |

`measured` 2026-11-28. A program that must draw many fonts in one file can bound its peak this way; one font per file (`crui::font_of`) does the same without the extra lines. Whether the documentation shows the trick is the owner's decision; it is not shown yet.

## What GCC knows

GCC Bugzilla refused automated reading on 2026-11-28 (an Anubis challenge). [PR 96197](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=96197), "excess memory use in constant evaluation", is listed in [compile-time.md](compile-time.md) as `summary`. It was not reread, so whether it covers the missing collection point is `unknown`. The owner should search Bugzilla for "ggc_collect constexpr namespace scope" before filing.

## A report the owner can file

GCC declines patches derived from LLM tools ([compile-diagnosis.md](compile-diagnosis.md), "What was reported to GCC"). The text below is analysis and a repro, with no patch. The owner files it from their own account, as a new enhancement or as a comment on PR 96197 if that one matches.

> **Summary:** C++: garbage of constant evaluation in namespace-scope variable initializers is not collected until the next function definition (or until EOF with -fsyntax-only)
>
> Each constant evaluation leaves GC garbage proportional to its work (about 400 bytes per `float` store into a constexpr heap array with GCC 16.2). The C++ front end calls `ggc_collect` after function definitions (`cgraph_node::finalize_function`), after function template bodies (`expand_or_defer_fn_1`), and in `c_parse_final_cleanups`, but not after a namespace-scope variable definition. A file that defines many constexpr variables with expensive initializers keeps the garbage of all of them until the next function definition: in the attached test, 40 such variables peak at 342 MB with `-c`, and at 35 MB with `--param=ggc-min-expand=0 --param=ggc-min-heapsize=0` when a function definition follows each variable. With `-fsyntax-only`, `expand_or_defer_fn_1` returns before `finalize_function`, so only function templates collect.
>
> In a real program (C++26 reflection, a TrueType rasterizer run in constant evaluation for each font), each namespace-scope font variable leaves about 0.7 GB, and nine of them peak at 6 GB.
>
> Would a collection point after the initializer of a namespace-scope variable that needed constant evaluation be safe, as the one after a function template body is? Garbage inside one long evaluation is a separate question.
>
> Reproduce: the file in the comment, `g++ -std=c++26 -c t.cpp` against the same file with `int fK() { return vK; }` after each variable, both with `--param=ggc-min-expand=0 --param=ggc-min-heapsize=0`. GCC 16.2.0; trunk not measured.

## Not done in the two hours

- What the 400 bytes of each store are: needs `-fmem-report` per allocation site (`--enable-gather-detailed-mem-stats`, which the Homebrew build lacks) or a GCC built for it.
- Trunk: Compiler Explorer shows no memory figure, and no local trunk build exists.
- Linux: measured on macOS only. GCC's GC defaults (`ggc-min-heapsize`) depend on the machine's memory, so the default-parameter column differs elsewhere; the GC-at-every-chance column does not.
