# Where a program allocates

What is known when a program is compiled need not be allocated while it runs. A program can fail its build when an object file starts to call an allocation function at a place that nobody listed, so that each remaining place has a name and a reason.

```cmake
cppreflectui_allocation_sites(app KNOWN known_allocations.txt)
```

The check reads the symbols of the object files of `app`, an executable or a static or object library, with the compiler's `nm`. It runs again when an object, the list or the tool changes, and needs Python 3. With Ninja the link of an executable waits for it, and for a static library the link of the program that uses it. A library is checked after it is built, with `all`, and so is every target with another generator.

## The list

One place a line, sorted: the object file without its `.o`, the function and why it allocates there. `*` as the object covers every object, for a function that the library's templates put into many of them. A line that starts with `#` is a comment.

```text
* lv_malloc: CppReflectUI's templates take coroutine frames and watcher nodes from LVGL's heap
music.cpp heap_caps_malloc: the sample ring, of a constant size, taken once at start (to become static)
```

The build fails for a place that the list does not name, for a line that no longer matches anything, so that the list cannot fall behind, and for a reason that starts with `TODO`:

```text
check_allocations: main.cpp calls malloc (the C heap) and known_allocations.txt does not list it: make it static storage, or list it in known_allocations.txt with its reason: "main.cpp malloc: <why>"
```

`--update` writes the list again from the objects or an archive: it keeps the reasons, drops the lines that match nothing and adds each new place with `TODO say why`. Give it the `nm` of the compiler that made the files.

```sh
python3 tools/check_allocations.py --nm xtensa-esp32s3-elf-nm --known known_allocations.txt --update build/esp-idf/main/libmain.a
```

## What counts

The functions of the C heap, every form of `operator new`, LVGL's heap, ESP-IDF's `heap_caps` heap, and the FreeRTOS calls that make a task, a queue, a semaphore, a timer, an event group or a stream buffer on the heap. Freeing is no place, and neither are the `...Static` calls or a function that only reads a heap. The families stand at the top of `tools/check_allocations.py`.

## What it does not see

The check sees a call that an object file makes, not what the called function allocates: `lv_label_create` allocates and is no place, and neither is what a library that is not among the files does. A wrapper of your own is a place where it is written, and its callers are not. Two objects with one file name count as one. With GCC's link-time optimisation an object holds no symbols that `nm` reads, and the check says so rather than pass.
