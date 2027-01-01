# Apps and faces a device installs at run time

Whether a device running CppReflectUI can download an app or a watch face and run it without a new firmware, in a fixed block of memory, against an API the app must match, and how safe that can be made. The device looked at is the watch's board, an ESP32-S3 with 16 MB of flash and 8 MB of external RAM. Looked up on 2027-01-01. Nothing here was run on a board. Two sections are measurements made on the desk from the watch's own image: "What a page needs from outside" and "A page linked alone for a fixed address".

In the tables, ESP-IDF means the tree the watch is built with: 6.3.0-dev at commit `5b795ce6`. A path with no link is a file of that tree.

## The short answer

- Native code that the chip downloads cannot be contained. The ESP32-S3 has one privilege level and no memory protection unit, and ESP-IDF 6 offers nothing that fences a module in. A native app is as trusted as the firmware: what protects the device is who signed it and how it was reviewed.
- The only software fence for this chip is WebAssembly. Its interpreters are 11 to 90 times slower than native code on similar chips, its compiled form has open bugs on the S3 with external RAM, and the one compiler that turns this C++26 code into WebAssembly is GCC trunk with a third-party back end, which this repository runs every night as an experiment.
- A face that is data and no code needs no fence at all. Wear OS went that way and made it the rule in 2026.
- Running a module straight from flash looks possible: ESP-IDF maps a data partition as code, and from 6.1 at an address the program chooses. Its own tests map such pages but never run code from them, so it is unproved until a board runs it.
- Secure Boot does not cover a data partition. The firmware checks a package's signature itself, and keeps its own counter against an older catalogue.
- A block of memory that an app must fit is feasible: `crui::page` already carries a page's size, and the compiler sums a page's block. Today that block holds only what is allocated while the page is built.
- Every page of the watch carries its own copy of each shared state. One image merges the copies; a module linked alone would read a copy nobody writes.

## Running code that was not linked in

| Claim | Where | Mark |
|---|---|---|
| A flash data partition can be mapped as code: `esp_partition_mmap(..., ESP_PARTITION_MMAP_INST)`. Access is aligned to 4 bytes and the pages are 64 KB. | `components/spi_flash/flash_mmap.c` | `source` 2027-01-01 |
| The chip has 512 MMU entries, 32 MB of addresses, shared by the firmware's code and constants, the external RAM and any further mapping. | `components/esp_hal_cache/esp32s3/include/hal/mmu_ll.h` | `source` 2027-01-01 |
| `esp_mmu_map` chooses the address. `esp_mmu_map_virt`, from ESP-IDF 6.1, maps at an address the caller names, only above the firmware's own mappings. Keeping that address the same from one firmware version to the next is the program's job. | `components/esp_mm/esp_mmu_map.c`, `include/esp_mmu_map.h` | `source` 2027-01-01 |
| ESP-IDF's tests map a partition with the executable capability, and map at a chosen address with the read capability. None of them calls code in such a mapping. | `components/esp_mm/test_apps/mmap_hw/main/test_mmap_hw.c`, `components/esp_mm/test_apps/mm/main/test_mmap.c` | `source` 2027-01-01 |
| A user of ESP-IDF 4.4 reported that an executable mapping of a partition failed. How it ended was not read. | [esp-idf issue 10373](https://github.com/espressif/esp-idf/issues/10373) | `summary` 2027-01-01 |
| Code in the chip's own RAM runs only with `CONFIG_ESP_SYSTEM_MEMPROT` off. With it on, which is the default, the heap gives no executable memory. | `components/esp_system/Kconfig`, `components/heap/port/esp32s3/memory_layout.c` | `source` 2027-01-01 |
| The permission setup of ESP-IDF covers the chip's own RAM and the RTC memory only. External RAM is served to both buses from one address range, so code placed there is writable and executable at once. | `components/esp_hw_support/port/esp32s3/esp_memprot.c` | `source` 2027-01-01 |
| `CONFIG_SPIRAM_XIP_FROM_PSRAM` moves only the firmware's own code into external RAM. | `docs/en/api-guides/external-ram.rst` | `source` 2027-01-01 |
| With flash encryption everything read through the cache is decrypted, so a slot for code must be an encrypted partition. | `docs/en/security/flash-encryption.rst` | `source` 2027-01-01 |
| Secure Boot checks the boot loader and the application images. A data partition is not checked. | `docs/en/security/secure-boot-v2.rst` | `source` 2027-01-01 |

What it means for us: code in flash is the better place. Flash mapped as code is not writable through a stray pointer, and RAM then holds only the app's data. The open question is whether a call into such a mapping works on this chip, and it is answered by a board check before anything is built on it. A module's address must be fixed by us, in a window above the firmware's mappings that every firmware version keeps free.

## Containing native code

| Claim | Where | Mark |
|---|---|---|
| The core has one ring, no memory protection unit and no page tables: `XCHAL_MMU_RINGS 1`, `XCHAL_HAVE_MPU 0`. | `components/xtensa/esp32s3/include/xtensa/config/core-isa.h` | `source` 2027-01-01 |
| The chip has a World Controller with two worlds and permission control for its own RAM, four regions of flash and four of external RAM aligned to 64 KB, DMA and each peripheral. | [technical reference manual](https://documentation.espressif.com/esp32-s3_technical_reference_manual_en.pdf), chapter 15 | `source` 2027-01-01 |
| ESP Privilege Separation covers the S3 and the C3, is labelled beta, and was last changed on 2022-12-12, for ESP-IDF 4.4.3. | [esp-privilege-separation](https://github.com/espressif/esp-privilege-separation) | `source` 2027-01-01 |
| ESP-TEE is for the C6, H2, C5 and C61. The component `esp_privilege` is for RISC-V chips and experimental. The documentation of ESP-IDF 6.1 has a TEE page for the C6 and none for the S3. | `components/esp_tee/Kconfig.projbuild`, `components/esp_privilege/Kconfig`, [TEE page](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32c6/security/tee/index.html) | `source` 2027-01-01 |
| A forum user claims a way round the chip's memory protection. Not confirmed. | [forum post](https://esp32.com/viewtopic.php?p=154604) | `summary` 2027-01-01 |

What it means for us: the worlds restrict what a bus access may reach, not which instructions run. Code in the second world could still mask interrupts and hang the device. Building a split of our own is possible in hardware and is the work of an operating system. So on this chip a native module is trusted code, and the texts about the feature say so. A chip with a user mode (RISC-V with PMP, a Cortex-M with an MPU) could run the same package unprivileged.

## Espressif's ELF loader

| Claim | Where | Mark |
|---|---|---|
| `espressif/elf_loader` 2.1.0, of 2026-11-02, Apache-2.0, supports the S3 and needs ESP-IDF 4.4.3 or newer. It has had 13 versions since December 2024. | [component registry](https://components.espressif.com/components/espressif/elf_loader) | `source` 2027-01-01 |
| An app is a shared object built with `-fPIC -shared -nostartfiles -nostdlib -fvisibility=hidden` and the entry `app_main`. | the archive's `elf_loader.cmake` | `source` 2027-01-01 |
| On Xtensa it applies the relocations `RELATIVE`, `GLOB_DAT` and `JMP_SLOT`, and ignores `RTLD`. Any other kind fails the load. | the archive's `esp_elf_xtensa.c` | `source` 2027-01-01 |
| Symbols are found by name in tables for libc, ESP-IDF, the customer and ones registered at run time. No version of an API is checked. | the archive's `esp_elf_adapter.c`, `symbols.py` | `source` 2027-01-01 |
| On the S3 code and data go to external RAM from the shared heap (`heap_caps_malloc`). There is no hook for a block of the app's own. | the archive's sources and README | `source` 2027-01-01 |
| Static constructors and destructors run. Exceptions and RTTI are not covered, and the host supplies the C++ run time. | the archive's README | `source` 2027-01-01 |
| It checks no signature. | the archive's README | `source` 2027-01-01 |
| Tactility, an operating system for the ESP32, uses version 2.1.0 and exports about 867 LVGL symbols to its apps. | [Tactility](https://github.com/TactilityProject/Tactility), `Tactility/idf_component.yml`, `Modules/lvgl-module/source/symbols.c` | `source` 2027-01-01 |

What it means for us: it proves that a C++ shared object with LVGL imported from the firmware runs on this chip. We do not take it: it loads into the shared heap, so no block bounds an app, it reads a whole ELF file on the device, and it checks neither a signature nor an API.

## Code for an address not known at link time

| Claim | Where | Mark |
|---|---|---|
| `-fPIC` on Xtensa is in real use: the ELF loader above, Zephyr's loadable extensions, which make it the default for shared libraries, and MicroPython's native modules. The toolchain's linker has scripts for shared objects. | [Zephyr](https://github.com/zephyrproject-rtos/zephyr) `arch/xtensa/core/elf.c`, `subsys/llext/Kconfig`; the toolchain's `ldscripts/elf32xtensa.xs` | `source` 2027-01-01 |
| MicroPython's linker for native modules turns the literal pools into a table of addresses and patches the `L32R` instructions. Zephyr patches `SLOT0_OP` too. | [MicroPython](https://github.com/micropython/micropython) `tools/mpy_ld.py`, `docs/develop/natmod.rst` | `source` 2027-01-01 |
| A MicroPython native module has no data and no static BSS, links only against a fixed table of exports, must match the version of its format, and has no route for C++. | same `natmod.rst` | `source` 2027-01-01 |

What it means for us: Xtensa reaches an address through a 32-bit word in a literal pool, so a module linked for a fixed address needs only those words filled in for what lies outside it. That is one kind of patch, and it can be made once, when the module is installed. Whether a CppReflectUI page links that way was measured afterwards: see "A page linked alone for a fixed address". Nothing of this framework was built with `-fPIC`.

## WebAssembly

| Claim | Where | Mark |
|---|---|---|
| WAMR has a classic and a fast interpreter, ahead-of-time code and a form that runs in place, with an Xtensa target. Version 2.4.6 is of 2026-11-17; the component registry has 2.4.0 of 2025-08-01. | [wasm-micro-runtime](https://github.com/bytecodealliance/wasm-micro-runtime) README | `source` 2027-01-01 |
| "AoT binaries are considered trusted": compiled code is a sandbox only when the store compiles and signs it. | same repository, `doc/security_need_to_know.md` | `source` 2027-01-01 |
| On the S3 with external RAM the compiled code is called at a data-bus address, and builds at the default size level lose `L32R` relocations. The two pull requests that fix it were not merged. Their author reports a game of 92 KB using 5,236 bytes of the chip's own RAM after loading. | same repository, issues 5145 and 5147, pull requests 5146 and 5148 | `source` 2027-01-01 |
| Memory is a linear block in pages of 64 KB with a maximum, and the run time allocates from a pool of its own. Counting instructions works in the interpreters only. | same repository, `doc/memory_tune.md`, `doc/build_wamr.md` | `source` 2027-01-01 |
| A host function is registered with a signature text. `*`, `~` and `$` make the run time check a pointer; anything else the host checks itself. | same repository, `doc/export_native_api.md` | `source` 2027-01-01 |
| Code size on a Cortex-M4F, the vendor's figures: fast interpreter 58.9 KB, classic 56.3 KB, ahead-of-time run time 29.4 KB, WASI libc 21.4 KB. | same repository, `doc/memory_usage.md` | `source` 2027-01-01 |
| On an ESP32-C6, bubble sort: WAMR uses about 480 KB of RAM and wasm3 156 KB; wasm3 takes 6,358 µs against 577.5 µs native, about 11 times slower. | [arXiv 2512.00035](https://arxiv.org/html/2512.00035) | `source` 2027-01-01 |
| CoreMark on an ESP32: WAMR classic 6.7, fast 11.0, wasmi 17.3. No native figure is given. | [arXiv 2604.27570](https://arxiv.org/html/2604.27570v1) | `source` 2027-01-01 |
| On a Cortex-M4, against native: ahead-of-time 2.2 to 3.4 times slower, wasm3 37, WAMR fast 43, classic 86. | a discussion that cites doi 10.1145/3736169, whose PDF could not be read | `summary` 2027-01-01 |
| wasm3 says it needs about 64 KB of code and 10 KB of RAM; it announced minimal maintenance and released twice in 2026. wasmi 2.0.6 is of 2026-12-11 and is written in Rust. | [wasm3](https://github.com/wasm3/wasm3), [wasmi](https://github.com/wasmi-labs/wasmi) | `source` 2027-01-01 |
| Espressif's ESP-WASMachine, a preview, gives a module 435 LVGL functions through one `call_native_func(id, argc, argv)`. `lv_obj_set_pos` and `lv_obj_delete` take a host pointer from the module unchecked, `map_ptr` passes any address on, and the function number is signed with only its upper bound checked. | [esp-wasmachine](https://github.com/espressif/esp-wasmachine) `components/wasmachine_ext_wasm_native/src/wm_ext_wasm_native_lvgl.c` | `source` 2027-01-01 |
| WAMR's own GUI framework gives a module numbers in place of pointers, checks them and cleans up per module. It has a button, a label, a list and a container, on an old LVGL, unchanged since May 2024. | [wamr-app-framework](https://github.com/bytecodealliance/wamr-app-framework) `app-framework/wgl/native/` | `source` 2027-01-01 |
| Clang has neither reflection nor contracts. A fork has reflection as an experiment. GCC's main branch has no WebAssembly back end. | [Clang's C++ status](https://clang.llvm.org/cxx_status.html), [the fork](https://github.com/bloomberg/clang-p2996), [GCC's `gcc/config`](https://github.com/gcc-mirror/gcc) | `source` 2027-01-01 |
| GCC trunk with a third-party back end builds this repository's browser example, at `-O2` only. | [web-target.md](web-target.md) | `measured`, see that note |

No figure for native against WebAssembly on an S3 was found, and none for drawing a screen through a bridge.

What it means for us: WebAssembly is the one route for an app by an author nobody reviews, and it is not usable today. It fences a module in only as far as each host function checks its arguments, and Espressif's bridge shows how that goes wrong. A bridge of ours would hand out numbers, not pointers. It stays a study; the package keeps a kind for it.

## What a page needs from outside

Measured on 2027-01-01 with `nm` and `size` from the Xtensa toolchain on the object files of the watch's image, built from main at `81149391`.

| Measured | Value | Mark |
|---|---|---|
| Page objects (one file of `examples/watch/screens/` each) | 23 | `measured` 2027-01-01 |
| Distinct symbols they need from outside | 209 | `measured` 2027-01-01 |
| LVGL functions among them | 140: 38 of `lv_obj_`, 16 of `lv_anim_`, 13 of `lv_indev_`, 10 of `lv_event_`, 8 of `lv_timer_`, 7 each of `lv_subject_`, `lv_display_`, `lv_arclabel_` and `lv_arc_`, the rest in smaller groups | `measured` 2027-01-01 |
| Objects of the library among them | 11, each a `crui::font_object` named by a token | `measured` 2027-01-01 |
| The watch's and the board's own symbols | 24 | `measured` 2027-01-01 |
| Helpers of the C and C++ run time (`__adddf3`, `__cxa_atexit`, `memcpy`, `snprintf`, `std::terminate`, `cos`, `sin`, `hypot`, the settings symbol `cppreflectui_settings_<hash>`) | about 30 | `measured` 2027-01-01 |
| Text of one page | 8,095 bytes (torch) to 80,945 bytes; 17,348 for the stopwatch, 11,345 for the weather, 19,137 for the timer; 532,272 bytes in all | `measured` 2027-01-01 |
| Weak definitions in each page object | one of every shared state (`watch::clock`, `watch::date`, `watch::kept`, `watch::nav`, `watch::rest` and about ten more, with their guard variables), and 53 of `crui::detail::source_ops_of` | `measured` 2027-01-01 |

The list of weak symbols was cut at 25 lines and held objects only. The section after this one lists them in full for one page.

What it means for us:

- The API an app needs is small enough to list: about 140 LVGL functions, the fonts, and the program's published values. It is not LVGL's whole surface.
- A shared state is an `inline` variable, so each page object has a copy and the linker keeps one. A module linked alone keeps its own. Whatever exists once in a program must be imported by a module, never defined in it: the shared states, the library's inline state, and every function the library recognises by its address (`detail::turn_handler_cb`, `detail::state_step`, the tag of a transition).
- A test on the desk must not hide this. A host's loader merges weak symbols of a shared library with the program's, so the desk module is built with hidden visibility.

## A page linked alone for a fixed address

Measured on 2027-01-01, on the desk. Each of the 23 page objects of the watch's image was linked alone by the toolchain's `ld` with `-q --gc-sections`: code and constants for a window of flash at `0x42C00000`, data for a block of RAM, and each symbol it lacks given a stand-in address in the firmware's region. `-q` keeps the relocations, so a script could sort them by what they point at. The objects are the ones of the image, compiled with `-mlongcalls -O2`; nothing was compiled for this but the stack figures.

| Measured | Value | Mark |
|---|---|---|
| Pages that link alone for a fixed address | 23 of 23, with no complaint of the linker | `measured` 2027-01-01 |
| Kinds of relocation in code and data | three: `R_XTENSA_SLOT0_OP`, always to the module's own code; `R_XTENSA_ASM_EXPAND`, the mark of a long call; and a word of 32 bits that holds an address | `measured` 2027-01-01 |
| Instructions that name an outside address | none. Every call out is a long call through a word: 163 to 1,413 call sites a page | `measured` 2027-01-01 |
| Words that name an import | 54 to 167 a page, for 49 to 156 distinct imports. In the dice page 65 words for 59 imports: 53 in the literals of its code and 12 in its constants (a font in a constant style, a widget class in a theme entry) | `measured` 2027-01-01 |
| Words that name the module's own RAM | 39 to 248 a page, 43 in the dice page | `measured` 2027-01-01 |
| Flash of a page linked alone | 7,039 bytes (torch) to 68,204 (map); dice 9,011; 477,270 for all 23 | `measured` 2027-01-01 |
| Statics of a page linked alone | 972 to 1,400 bytes for 11 of the pages; 1,636 to 3,280 for five (media, face, wifi, quick_settings, wifi_password); 5,192 to 5,476 for four (notification, messages, about, launcher); agenda 14,868; navigation 60,776; map 1,218,468 | `measured` 2027-01-01 |
| Largest stack frame among the 56 functions of the dice page (`-fstack-usage`) | 64 bytes, and no frame of a size known only at run time | `measured` 2027-01-01 |
| With stand-in addresses outside the gigabyte of the window the linker refuses each call out: "windowed longcall crosses 1GB boundary; return may fail" | seen with the stand-ins at 0 | `measured` 2027-01-01 |

What the dice page defines for itself when it is linked alone:

| What | Which | Mark |
|---|---|---|
| The program's shared states, each an `inline` variable of `examples/watch/state.hpp` | 15: `watch::kept` (240 bytes), `watch::rest` (148), `watch::panel_light` (120), `watch::nav` (108), `watch::call_way` (72), and `watch::clock`, `date`, `blink`, `guided`, `has_motor`, `pairing_code`, `restarts_asked`, `route_paused`, `side`, `torch_on` at 16 each; with a guard for each and 16 calls of `__cxa_atexit` at its start | `measured` 2027-01-01 |
| State of the library that exists once | the queue of deferred work (`detail::after_sources()::queue`), the idle frame of tasks (`detail::idle_frame_of_tasks`), the switch of page memory (`detail::outside_pages`) | `measured` 2027-01-01 |
| Functions found by their address | `detail::turn_handler_cb`, which the encoder's code compares with. Also the callbacks `detail::drop_nodes`, `detail::sleep_source::elapsed_cb` and `detail::rest_engine::display_ends`, which are added and removed by address: a copy is harmless only while the same side does both | `measured` 2027-01-01 |
| Constants, where a copy does no harm | 40 template parameter objects (constant styles and theme entries), the tables `source_ops_of<...>::ops`, Signal's press transition | `measured` 2027-01-01 |
| Weak functions | 47, 6,477 of the 7,523 bytes of its code. The destructor of `watch::settings` alone is 2,408 bytes and that of `crui::screen_rest` 992: code for states the page should never own | `measured` 2027-01-01 |

What it means for us:

- The assumption holds on the desk: a page links for a fixed address, and what is not known until install is a list of 32-bit words. Binding a module is filling in about 50 to 170 words once; no instruction is patched.
- A window must lie in the gigabyte of the code it calls. The firmware's code, the chip's ROM and the window at `0x42...` all lie in `0x40000000` to `0x7FFFFFFF`.
- Constants are read through the data bus. The chip shows one mapped page at `0x42000000` plus its offset for code and at `0x3C000000` plus the same offset for data (`SOC_MMU_LINEAR_ADDR_MASK` in `components/soc/esp32s3/include/soc/ext_mem_defs.h`), so a module's constants are linked for the second address of the same page. Not yet run on a board.
- A block of RAM at an address fixed for its kind makes the words that name the module's own RAM final at link time too. Otherwise they are bound like the imports.
- A module must not include the program's header of states as the firmware's pages do: it would own a copy of each, build it at its start and register its destructor. It needs the same names as declarations, and the firmware as their one owner. Then most of the weak code above goes away, and a page like the dice is nearer 2 KB than 9.
- The copy of `detail::turn_handler_cb` shows the harm without any crash: the encoder finds a widget that takes turns by comparing its callback with the firmware's function, so a module's `.on_turned` would never be found.
- The sizes above are of pages written for one image. Pages with large statics (navigation, map) hold buffers that a module would have to declare as its room.

## The block of an app

| Claim | Where | Mark |
|---|---|---|
| `crui::page` holds a page's size, alignment and block size, and the functions that build and end it. It is how `crui::shown` runs a page of another file. | `include/crui/shown.hpp` | `source` 2027-01-01 |
| `page_block_of` sums a page's block at compile time from the tree and LVGL's struct sizes. | `include/crui/shown.hpp`, `lib/page_memory/` | `source` 2027-01-01 |
| Page memory takes what LVGL allocates while a page is built. What is allocated later comes from the shared pool: a task's frame (`lv_malloc`), the rows of `crui::each`, a text set afterwards. | `include/crui/detail/page_memory.hpp`, `include/crui/task.hpp` | `source` 2027-01-01 |
| `crui::runtime` builds a screen from a JSON document against reflected tables and is fuzzed. A document has no live values, no design tokens, no pictures, no handlers. | `include/crui/runtime.hpp`, `fuzz/runtime_document.cpp` | `source` 2027-01-01 |

What it means for us: the seam and the arithmetic exist. What is missing is that a block bounds an app for its whole life, and a way to end an app that would go over it.

## How others do it

| System | How an app runs | What it checks | Mark |
|---|---|---|---|
| Pebble | Native ARM code, unprivileged under the MPU, entering the kernel by a supervisor call. The header holds the versions of the format and the SDK, sizes, the entry, a CRC and the place where the firmware writes the address of its jump table. Code and heap are 24, 64 or 128 KB by watch. | An app runs when its SDK major equals the firmware's and its minor is not newer. A CRC; no signature was seen in the loader. | `source` 2027-01-01 |
| Flipper Zero | An ELF file copied from the card to RAM and relocated. Imports are found by hash in a sorted table generated from `api_symbols.csv`. | Removing or changing a symbol raises the major version; the loader compares majors and says "Outdated App" or "Outdated Firmware". No signature and no isolation. The catalogue builds each app itself from a public repository at a named commit. | `source` 2027-01-01 |
| Garmin Connect IQ | Bytecode in a virtual machine. Five kinds of app, each with its own part of the API. | Permissions declared in the manifest and asked at install; a lowest API level; packages signed with a developer's RSA-4096 key, unsigned ones deleted, a higher trust for what the store signed; the store reviews. | `source` 2027-01-01 |
| Wear OS Watch Face Format | No code: XML that the platform draws, with arithmetic over a fixed set of functions. | A validator computes the memory: 10 MB in ambient mode and 100 MB when interactive. Required since January 2026. | `source` 2027-01-01 |
| Zepp OS | A watch app, a settings app and a service on the phone. | `app.json` declares permissions and the lowest, compatible and target API versions. | `source` 2027-01-01 |
| Bangle.js | JavaScript source interpreted by Espruino on a device of 256 KB. | `*.boot.js` files run at start in the one global scope. | `source` 2027-01-01 |
| Tock | Processes isolated by the MPU. A header (lowest RAM, kernel version) and footers with credentials (SHA-2, RSA). | The kernel's policy can require a credential before a process runs. | `source` 2027-01-01 |
| Zephyr loadable extensions | A relocatable or shared ELF, on Xtensa too, against a table of exports. | Not in a user memory domain unless the program adds it. The documentation warns about start-up code of an ELF that is not trusted. | `source` 2027-01-01 |
| Toit | Containers of a virtual machine, installed at run time without a new flash. | A container is tied to the exact SDK version of the firmware. | `source` 2027-01-01 |
| MicroPython native modules | Position-independent Xtensa code. | Version and architecture; a mismatch raises an error. | `source` 2027-01-01 |

Where each was read:

- Pebble: [PebbleOS](https://github.com/coredevices/PebbleOS) (`pebble_process_info.h`, `process_loader_storage.c`, `app_install_manager.c`, `kernel/arch/arm/syscall.c`; today's firmware, not the classic one) and the [hardware table](https://developer.repebble.com/guides/tools-and-resources/hardware-information/).
- Flipper: [the firmware](https://github.com/flipperdevices/flipperzero-firmware) (`documentation/AppsOnSDCard.md`, `lib/flipper_application/application_manifest.c`, `applications/services/loader/loader.c`) and [the catalogue](https://github.com/flipperdevices/flipper-application-catalog) (`documentation/Manifest.md`).
- Garmin: [security](https://developer.garmin.com/connect-iq/articles/core-topics/Security.html), [manifest and permissions](https://developer.garmin.com/connect-iq/articles/core-topics/Manifest_and_Permissions.html), [submitting an app](https://developer.garmin.com/connect-iq/submit-an-app).
- Wear OS: [the announcement](https://android-developers.googleblog.com/2023/05/introducing-watch-face-format-for-wear-os.html), [memory usage](https://developer.android.com/training/wearables/wff/memory-usage), [arithmetic expressions](https://developer.android.com/reference/wear-os/wff/common/attributes/arithmetic-expression), [Watch Face Push](https://developer.android.com/training/wearables/watch-face-push).
- Zepp: [app.json](https://docs.zepp.com/docs/reference/app-json/), [architecture](https://docs.zepp.com/docs/guides/architecture/arc/). Bangle.js: [the device](https://www.espruino.com/Bangle.js2), [BangleApps](https://github.com/espruino/BangleApps).
- Tock: [the binary format](https://github.com/tock/book/blob/master/src/doc/tock_binary_format.md), [application identity](https://github.com/tock/tock/blob/master/doc/reference/trd-appid.md). Zephyr: `doc/services/llext/` of [its repository](https://github.com/zephyrproject-rtos/zephyr). Toit: [containers](https://docs.toit.io/tutorials/containers/).

What went wrong elsewhere:

| Claim | Where | Mark |
|---|---|---|
| Pebble, CVE-2016-10702: a crafted UUID in an app's header let it read another app's flash and reach its JavaScript. The loader trusted an identity the package stated about itself. | [NVD](https://services.nvd.nist.gov/rest/json/cves/2.0?cveId=CVE-2016-10702) | `source` 2027-01-01 |
| Garmin, 2023: researchers reported 13 flaws in the loader of the virtual machine and in its native bindings, a bypass of permissions and native code execution among them. Bindings trusted lengths that came from the package. | [the write-up](https://www.anvilsecure.com/blog/compromising-garmins-sport-watches-a-deep-dive-into-garminos-and-its-monkeyc-virtual-machine.html) | `source` 2027-01-01 |
| Fitbit ended the install and update of third-party apps on 2026-11-28. | [the notice](https://support.google.com/googlehealth/answer/14226056?hl=en) | `source` 2027-01-01 |
| Garmin's memory by kind of app, 32 KB for a data field to 1 MB for an app, is from a forum. Fitbit's early heap of 64 KB is from a forum too. | [Garmin forum](https://forums.garmin.com/developer/connect-iq/f/discussion/418612/device-memory-limits), [Fitbit forum](https://community.fitbit.com/t5/SDK-Development/64KB-heap-size-limit-Seriously/td-p/2614716) | `summary` 2027-01-01 |

What it means for us: take a table of exports with a rule for versions, a store that builds from source, a part of the API and permissions for each kind of app, and faces as data with a validator that computes their memory. Avoid trusting anything a package says about itself before its signature is checked, bindings that believe a length from the package, and a store whose end stops people installing again.

## Delivering a package

| Claim | Where | Mark |
|---|---|---|
| The Update Framework has four roles (root, targets, snapshot, timestamp) and names the attacks: arbitrary installation, rollback, indefinite freeze, mix and match, wrong software, fast forward, endless data, extraneous dependencies, key compromise. | [specification](https://theupdateframework.github.io/specification/latest/) | `source` 2027-01-01 |
| Uptane 2.1.0 splits a director and an image repository. Its partial verification is the time and the director's targets. | [standard](https://uptane.org/docs/latest/standard/uptane-standard) | `source` 2027-01-01 |
| SUIT: RFC 9019 is the architecture and RFC 9124 the information model. The manifest is still a draft (version 38, in the RFC Editor's queue). A sequence number that only grows is required. | [RFC 9019](https://www.rfc-editor.org/rfc/rfc9019.txt), [RFC 9124](https://www.rfc-editor.org/rfc/rfc9124.txt), [the draft](https://datatracker.ietf.org/doc/draft-ietf-suit-manifest/) | `source` 2027-01-01 |
| mDNS assumes hosts that cooperate (section 21). | [RFC 6762](https://www.rfc-editor.org/rfc/rfc6762.txt) | `source` 2027-01-01 |
| ESP-IDF's HTTPS OTA refuses an `http://` address unless an option for testing is set. | `components/esp_https_ota/Kconfig` | `source` 2027-01-01 |
| Matter's update image has a header with vendor, product, version, the range of versions it applies to and a digest, and no signature field. | [ota_image_tool.py](https://github.com/project-chip/connectedhomeip/blob/master/src/app/ota_image_tool.py) | `source` 2027-01-01 |
| ESP RainMaker's update refuses another project name, the same version or a lower secure version, and rolls back when it cannot connect again. | [esp_rmaker_ota.c](https://github.com/espressif/esp-rainmaker/blob/master/components/esp_rainmaker/src/ota/esp_rmaker_ota.c) | `source` 2027-01-01 |

What it means for us: a signature protects a package over any transport, so a store can be plain files on any host. The smallest set that answers the named attacks is an offline root key that names a signing key, and a signed catalogue with a version that only grows, an expiry, and the length and hash of each package. Expiry needs a clock the device can trust: without a set clock nothing is installed from the network. Finding a store on the local network is a hint and never a reason to trust it. SUIT's command sequences are more than a store of files needs.

## Checking a signature on the chip

| Claim | Where | Mark |
|---|---|---|
| ESP-IDF 6.0 moved to Mbed TLS 4.0 with PSA as its main interface. | [migration guide](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32s3/migration-guides/release-6.x/6.0/security.html) | `source` 2027-01-01 |
| ECDSA and LMS are there. No Edwards curve was found in TF-PSA-Crypto 1.0.0 or in ESP-IDF 6.1's options; Ed25519 would come from the component `espressif/libsodium`. | [crypto_config.h](https://github.com/Mbed-TLS/TF-PSA-Crypto/blob/v1.0.0/include/psa/crypto_config.h), `components/mbedtls/Kconfig`, [libsodium component](https://components.espressif.com/components/espressif/libsodium) | `source` 2027-01-01 |
| The chip has units for big numbers, SHA, HMAC and a digital signature with a hidden RSA key, which signs for the device's identity and verifies nothing. It has no unit for elliptic curves. | `components/soc/esp32s3/include/soc/soc_caps.h`, [DS peripheral](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32s3/api-reference/peripherals/ds.html) | `source` 2027-01-01 |
| On an S3 at 240 MHz, with another library than Mbed TLS, in software and with the hardware: RSA-3072 verification 83 and 57 ms, ECDSA P-256 66 and 60 ms, Ed25519 24 ms in software, SHA-256 2.3 and 26 MB a second. No figure of Espressif's was found. | [a vendor's benchmark](https://oryx-embedded.com/benchmark/espressif/crypto-esp32-s3.html) | `source` 2027-01-01 |
| The watch's image turns the hardware SHA and AES off. | `ports/esp32s3_amoled_175/watch/sdkconfig.defaults` | `source` 2027-01-01 |
| Secure Boot V2 on the S3 is RSA-PSS only, with up to three key digests that can be revoked. Its rollback protection is a version in eFuses with 16 steps, for the firmware only. | [Secure Boot V2](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32s3/security/secure-boot-v2.html), `components/bootloader/Kconfig.app_rollback` | `source` 2027-01-01 |
| The keys of an encrypted NVS come from flash encryption or from an HMAC key in an eFuse. | [NVS encryption](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32s3/api-reference/storage/nvs_encryption.html) | `source` 2027-01-01 |

What it means for us: ECDSA P-256 with SHA-256 is in the image already, so a first version needs no new component. By the benchmark's software figure a package of 512 KB hashes in about 0.2 s; this is not measured here. Flash encryption gives secrecy and no proof of origin, and an encrypted NVS can still be put back to an older state, so the counter against an old catalogue is weaker than an eFuse. A check in software does not stop someone who can write the flash: that needs Secure Boot, which a product turns on and this board does not.

## European rules

| Claim | Where | Mark |
|---|---|---|
| Cyber Resilience Act, Regulation (EU) 2024/2847: it applies from 2027-12-11, and its Article 14 on reporting from 2026-09-11 (Article 71). | [the regulation](http://publications.europa.eu/resource/celex/32024R2847) | `source` 2027-01-01 |
| An early warning within 24 hours of a vulnerability that is actively exploited, for products already on the market too (Article 14). | same | `source` 2027-01-01 |
| Support for at least five years, or the shorter time the product is expected to be used; each security update stays available for at least ten years or the rest of the support (Article 13). | same | `source` 2027-01-01 |
| Security updates, automatic by default with a way to turn them off; the integrity of programs (Annex I, part I). A bill of materials; security updates apart from others where that can be done; secure distribution; free and without delay (Annex I, part II). | same | `source` 2027-01-01 |
| Stewards of open-source software need a cybersecurity policy and cooperate with the authorities; they are not fined (Articles 24 and 64). Open-source software outside a commercial activity is outside the scope (recitals). | same, and [the Commission's summary](https://digital-strategy.ec.europa.eu/en/policies/cra-summary) | `source` 2027-01-01 |
| Radio Equipment Directive: Delegated Regulation 2022/30 applies from 2025-08-01 and is repealed from 2027-12-11. EN 18031-1, -2 and -3 are cited with restrictions. | [2022/30](http://publications.europa.eu/resource/celex/32022R0030), [2026/339](http://publications.europa.eu/resource/celex/32026R0339) | `source` 2027-01-01 |
| EN 303 645 V3.1.3: a secure update mechanism (5.3-2), cryptography of best practice (5.3-7), updates over a network are verified (5.3-10, "shall"), the support period is published (5.3-13), secure boot (5.7-1, "should"). | [the standard](https://www.etsi.org/deliver/etsi_en/303600_303699/303645/03.01.03_60/en_303645v030103p.pdf) | `source` 2027-01-01 |

What it means for us: this is not legal advice. A product with a store publishes a bill of materials for each package, keeps updates available, and says for how long. Our reading is that an app sold for money is a product in scope by itself, and that whoever runs a store may be a distributor. The clause text of EN 18031 was not read.

## C++26 in GCC 16

C++26 support in GCC 16 is experimental and the default standard is gnu++20.

| Feature | State | Mark |
|---|---|---|
| Reflection (P2996, `-freflection`) with `define_aggregate`; annotations; expansion statements; `define_static_array` and its relatives | in 16 | `source` 2027-01-01 |
| `consteval` blocks | in 16 (seen in the parser's source, not on the status page) | `source` 2027-01-01 |
| Contracts (P2900) with the semantics `ignore`, `observe`, `enforce` and `quick_enforce` | in 16 | `source` 2027-01-01 |
| A contract that is always enforced (P4451) | 17 only | `source` 2027-01-01 |
| `#embed`, pack indexing | since 15 | `source` 2027-01-01 |
| `constexpr` exceptions; erroneous behaviour for an uninitialised read (P2795) | in 16 | `source` 2027-01-01 |
| Trivial relocation (P2786) | removed from C++26 | `source` 2027-01-01 |
| `std::inplace_vector`, `std::function_ref`, `std::copyable_function`, saturation arithmetic, `std::start_lifetime_as`, `<debugging>`, `std::simd` | in 16 | `source` 2027-01-01 |
| `std::hive`; senders of `std::execution` | not in 16 and not in trunk | `source` 2027-01-01 |
| Library hardening (P3471) | 16 has the checks of `_GLIBCXX_ASSERTIONS`; the `__cpp_lib_hardened_*` macros are in trunk only | `source` 2027-01-01 |
| `start_lifetime`, `is_within_lifetime` | 17 only | `source` 2027-01-01 |

Read in [the C++ status page](https://gcc.gnu.org/projects/cxx-status.html), [the changes of 16](https://gcc.gnu.org/gcc-16/changes.html) and [of 17](https://gcc.gnu.org/gcc-17/changes.html), and libstdc++'s `version.def` of the 16.2.0 release in [GCC's mirror](https://github.com/gcc-mirror/gcc). The removal of trivial relocation is in [P3920](https://www.open-std.org/JTC1/sc22/wg21/docs/papers/2025/p3920r0.html).

Hardening on this target:

| Option | On Xtensa with ESP-IDF | Mark |
|---|---|---|
| `-fhardened` | GNU/Linux only | `source` 2027-01-01 |
| `_GLIBCXX_ASSERTIONS` | on by default only at `-O0`; a program defines it | `source` 2027-01-01 |
| `-fsanitize=bounds-strict,object-size` with `-fsanitize-trap` | the trap form needs no run-time library; GCC says nothing specific to Xtensa | `source` 2027-01-01 |
| `-ftrivial-auto-var-init` | C++26 reads an uninitialised variable as erroneous behaviour, and GCC's default is zero. ESP-IDF 6.2 and later pass `uninitialized` by default. The watch's image has `CXX_TRIVIAL_AUTO_VAR_INIT_UNINITIALIZED=y`. | `source` 2027-01-01 |
| `-fstack-protector-strong` | through `CONFIG_COMPILER_STACK_CHECK_MODE`, default none. The watch's image has none. | `source` 2027-01-01 |
| `-fstrict-flex-arrays=3` | C and C++ | `source` 2027-01-01 |
| The attribute `counted_by` | C only | `source` 2027-01-01 |
| The analyzer's taint warnings | exist; GCC 16 says the analyzer is unlikely to be usable on production C++ | `source` 2027-01-01 |

Read in GCC 16.2's manual ([instrumentation](https://gcc.gnu.org/onlinedocs/gcc-16.2.0/gcc/Instrumentation-Options.html), [optimisation](https://gcc.gnu.org/onlinedocs/gcc-16.2.0/gcc/Optimize-Options.html), [C dialect](https://gcc.gnu.org/onlinedocs/gcc-16.2.0/gcc/C-Dialect-Options.html), [static analyzer](https://gcc.gnu.org/onlinedocs/gcc-16.2.0/gcc/Static-Analyzer-Options.html), [libstdc++'s macros](https://gcc.gnu.org/onlinedocs/gcc-16.2.0/libstdc++/manual/manual/using_macros.html)), ESP-IDF's top `Kconfig` and `CMakeLists.txt`, and `ports/esp32s3_amoled_175/watch/sdkconfig`.

What it means for us:

- Reflection reads a struct's members and their offsets, so an app and a firmware can each compute a number for the layout of what passes between them, and a mismatch is found before any code runs. The same description of a package's header gives its checked reader and the data the Python tools read.
- A manifest of permissions is a JSON file read into a struct by reflection, as a program's settings are, and an API that needs a permission refuses at compile time.
- Contracts at the API run as `quick_enforce` on the chip, as the Arm slice does already.
- Saturation arithmetic is for sizes that come from a package.
- Zero-initialisation and the stack protector are off in the watch's image. What each costs in flash and frame time is to be measured before either is proposed.

## Memory safety, as authorities put it

| Claim | Where | Mark |
|---|---|---|
| "The Case for Memory Safe Roadmaps" (2023) asks makers to publish a roadmap. | [the paper](https://ic3.gov/CSA/2023/231206.pdf) | `source` 2027-01-01 |
| The guide of CISA and NSA of June 2025 calls memory-safe languages the most comprehensive mitigation. | [the notice](https://www.cisa.gov/news-events/alerts/2025/06/24/new-guidance-released-reducing-memory-related-vulnerabilities) | `source` 2027-01-01 |
| CISA lists a product in a memory-unsafe language with no roadmap among bad practices. | [the page](https://www.cisa.gov/resources-tools/resources/product-security-bad-practices) | `source` 2027-01-01 |
| C++26 answers with library hardening, contracts and erroneous behaviour. Profiles are not in it. C++26 is not published yet: its approval ballot did not pass unanimously and a second one is planned. | [a trip report of November 2026](https://herbsutter.com/2026/11/21/c26-is-done-again-trip-report-november-2026-iso-c-standards-meeting-buzios-brazil/) | `source` 2027-01-01 |

What it means for us: a text that advertises this work says what the compiler and the tests prove, and does not call C++ memory safe.

## The choices, side by side

| | Fence | Speed | RAM | Compiler for this code | State |
|---|---|---|---|---|---|
| Native, loaded into external RAM | none | native; running from external RAM not measured | code and data | the firmware's GCC 16.2 | a released loader exists; its shortcomings are above |
| Native, run from a flash slot | none | as the firmware | data only | the same | the mapping exists; no ready loader; a call into it is unproved |
| WebAssembly, interpreted | the linear memory, as strong as the host functions | 11 to 90 times slower where measured | pages of 64 KB and the run time | GCC trunk with a third-party back end | a live run time; weak or sleeping GUI bridges |
| WebAssembly, compiled | only when the store compiles and signs | 2 to 3 times slower (`summary`) | code and linear memory | the same, and a compiler that needs Espressif's LLVM | open bugs on the S3 |
| Data only | no code runs; the reader is what an attacker reaches | the firmware's | widgets on the host's heap | the firmware only | `crui::runtime` exists, with no live values yet |

## Decided on 2027-01-01

The owner chose, after reading the above: native modules that run from flash first, with loading into external RAM as the fallback; faces as data in the same work; permissions declared by an app and checked at compile time as far as that goes; packages signed by the project only, after a review by tools and an agent that a person signs off; a static signed catalogue; an offline root key and a signing key in CI; no eFuse burned on this board; the fence of the chip's two worlds and WebAssembly studied, not built.

## Not known

- Whether code runs from a mapped data partition on this chip, and at what speed against the firmware's own code.
- The full list of what must exist once in a program. It is known for one page; the library has no mark for such a thing yet.
- How large a page is once it imports the shared states and does not own them.
- The flash and RAM the ELF loader costs, WAMR's size on Xtensa, and any speed of WebAssembly on an S3.
- Whether a split into the chip's two worlds can be made secure (chapter 16 of the reference manual was not read).
- Hashing and signature times with Mbed TLS on this chip, with the hardware SHA on and off.
- What zero-initialisation and the stack protector cost the watch.
- The name of Zepp's engine and its limits; Garmin's official memory by kind of app; how Pebble's and Wear OS's packages are signed; the clause text of EN 18031.
