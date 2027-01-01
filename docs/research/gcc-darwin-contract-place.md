# A violated contract that names another function on macOS

On macOS a program built by GCC 16.2 can report a violated contract with the function, file and line of another contract, or crash while it prints the message. The condition it prints is the right one. The cause is in what GCC writes for Mach-O, not in CppReflectUI: three small files with no library show it.

Measured on 2027-01-01 with Homebrew's `g++-16` 16.2.0 for aarch64-apple-darwin, on `main` at 962c731d. Marks follow [README.md](README.md). Nothing was reported to GCC.

## What was seen

| Fact | Mark |
|---|---|
| A scenario program ran two scenarios in one process. The second looked for a text that the screen did not show and gave the empty widget to `crui::area_of`, which has the precondition that the widget exists. The program ended with "contract violation in function bool crui::detail::animation_source::arm(...) at .../crui/animate.hpp:397: static_cast<bool>(widget)". No animation was started. | `measured` 2027-01-01 |
| With a check for the empty widget before `crui::area_of` in that step, the same run ends with a `FAIL` line, a `RESULT` line and exit 1. So the contract that fired was the one of `crui::area_of`, and the function, file and line in the message were those of another contract. | `measured` 2027-01-01 |
| The watch's scenarios with two names in one process (`watch_scenarios face_bezel_quick_settings message_long`): the second makes a `crui::track` of a widget that is not there. The program prints "contract violation in function 0 at" and ends with a segmentation fault (exit 139). Each of the two passes when it runs alone. | `measured` 2027-01-01 |

## The reproducer

`common.hpp`:

```cpp
inline int shared = 1;
```

`loc_a.cpp`:

```cpp
#include "common.hpp"
void in_file_a(int x) pre(x > 0) { shared += x; }
```

`loc_b.cpp`:

```cpp
#include "common.hpp"
void in_file_a(int x);
void in_file_b(int x) pre(x > 10) { shared += x; }
int main() {
  in_file_a(1);
  in_file_b(5);  // violates the precondition of in_file_b
}
```

```sh
g++-16 -std=gnu++26 -c loc_a.cpp
g++-16 -std=gnu++26 -c loc_b.cpp
g++-16 loc_a.o loc_b.o -o loc_ab -lstdc++exp
./loc_ab
```

```text
contract violation in function void in_file_a(int) at loc_a.cpp:2: x > 10
[assertion_kind: pre, semantic: enforce, mode: predicate_false, terminating: yes]
```

The condition `x > 10` is the one of `in_file_b`. The function, the file and the line are those of `in_file_a`.

## Why

| Fact | Mark |
|---|---|
| The assembly of `loc_b.cpp` (`-S`) defines `_shared` in `.data` as a weak definition. The next thing it puts into `.data` is the record of the contract's place: two pointers to the file's and the function's name, the line and the column, under the label `Lsrc_loc0`. | `measured` 2027-01-01 |
| A label that starts with `L` is local to the assembler. The object file's symbol table holds `_shared` and no symbol for the record (`nm`). | `measured` 2027-01-01 |
| The object's relocation for the pointer to the record names `_shared` (`otool -rv`, an entry of `__DATA,__const`): the record is addressed as the weak symbol plus an offset. | `measured` 2027-01-01 |
| The assembly ends with `.subsections_via_symbols`. Under it Mach-O's linker divides a section at its symbols, so the record is part of the piece that `_shared` starts, and of a weak definition the linker keeps one copy. The copy it keeps is the one of `loc_a.o`, with the record of `in_file_a` behind it. | the directive: `measured` 2027-01-01; what the linker does with it: `recalled` |
| With `Lsrc_loc` changed to `lsrc_loc` in the two assembly files and nothing else, the program prints "contract violation in function void in_file_b(int) at loc_b.cpp:3: x > 10". The object file then has a symbol `lsrc_loc0` (`nm`), so the record is a piece of its own. GCC names the strings beside it in that way already (`l.str.0`, `lcontract_violation0`). | `measured` 2027-01-01 |
| At `-O1` and `-O2` the reproducer prints the right place. In the assembly of `-O2` the record comes before `_shared`, so it follows no weak definition. That is the order in which this one file is written, not a rule: an optimised build is not cleared. | `measured` 2027-01-01 |
| The presets `host-v96` and `host-v10` build without optimisation (`CMAKE_BUILD_TYPE` is `Debug`). The object of one page of the watch in that build (`screens/dice.cpp`) has 32 weak definitions in its data section: the program's `inline` states, the library's own, and their guards. | `measured` 2027-01-01 |
| ELF, which Linux and the embedded targets write, has no such division at symbols. Not tried there. | `recalled` |

## A report that may be the same

| Fact | Mark |
|---|---|
| GCC bug [109494](https://gcc.gnu.org/bugzilla/show_bug.cgi?id=109494), "inline const variables interfere with source_location", is about a linker warning of a direct access to a global weak symbol where `std::source_location` is used, and a comment says it is specific to Darwin. Only the title and those two statements were read, from a search result: the bug's page and the mailing list's archive refuse a read by a program. Whether it names this cause, and whether it is fixed, is not known. | `summary` 2027-01-01 |

## What it means for us

- On macOS the function, the file and the line of a violation are not to be trusted. The condition's text was right in every case seen. The stack of the crash report, or of a debugger, says where the program was.
- A violation may also crash with no message that can be read, when the bytes the handler takes for the record are another object's.
- `tests/expect_violation.cmake` asks for a result that is not zero and for the words "contract violation". It passes for a wrong place and for the crash above, and it never said which contract fired. The tests that use it still show that the program ended.
- The hosted checks run on Linux. A message read in a CI log is not affected, as far as the last row of "Why" holds.

## Not known

- Whether GCC trunk writes the record the same way.
- Whether bug 109494 is this cause.
- How often an optimised build of a real program puts a record behind a weak definition.
- A way to build on macOS that avoids it, other than the change of the label, which was made by hand in the assembly.
