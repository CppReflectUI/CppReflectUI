# Where the memory goes

The resource report says how a firmware's memory is used: by each screen of the application, by each part the screens share, by each part of the platform and, approximately, by each library feature. `tools/resource_report.py` makes it from the linker map of an ESP-IDF build. It reads the build and changes nothing in it: no code is added to the firmware.

The nightly run makes the report of the watch for the ESP32-S3 and uploads it as the artifact `resource-report`: `resources.md`, with tables and diagrams that GitHub renders, and `resources.json` with the same numbers in bytes, the commit and the toolchain.

## Make it yourself

Build the port, then run the tool in ESP-IDF's environment:

```sh
. $IDF_PATH/export.sh
tools/esp32s3-run.sh
python tools/resource_report.py --map build/esp32s3-watch/watch.map \
  --port ports/esp32s3_amoled_175/watch/resources.json --out build/esp32s3-watch/resources
```

The sizes are those of `esp-idf-size`, which comes with ESP-IDF. `--sizes` takes its raw JSON instead of running it.

## Read it

A region is a part of the device's memory with a capacity: the application's partition in flash, the internal RAM, the external RAM. Each capacity says where it comes from. Some bytes are in two regions: initialised data and code that runs from RAM are kept in flash and take RAM too.

The sizes are what the linker placed. What the program allocates while it runs, such as a heap or a task's stack that is not a static array, is not there.

A region has a table of its totals by kind and a table with one row for each screen, shared part, platform part and unclaimed rest. The rows add up to the linker's total. The tool fails instead of writing a report that does not add up.

| Kind | What it is | How exact |
|---|---|---|
| `screen` | The object files of one screen | The bytes the linker kept for these files |
| `shared` | Parts of the application that several screens use, such as fonts. They are never split between screens | As a screen |
| `platform` | Libraries the application stands on | As a screen |
| `unattributed` | What no row can honestly claim | |

A screen's row is exact for its object files, not for everything that the screen causes. Code from a header, such as a template that two screens use alike, is kept once and counted in the object file the linker took it from. So removing a screen can free less than its row says.

`unattributed` has up to three rows:

- `merged strings`: the linker makes one pool of the text literals of many files and gives all of it to the first of them. The tool takes back what is not that file's own.
- `linker padding`: the bytes between objects, mostly for alignment.
- `no pattern`: object files that the port file names nowhere.

## What a row is made of

In `resources.json` each row of a region has `parts`: the object files whose bytes make the row in that region, the largest first and then by name.

```json
{"name": "home", "kind": "screen", "bytes": 1000, "parts": [
  {"object": "libmain.a:home.cpp.obj", "bytes": 900,
   "symbols": [{"symbol": "_ZN3app4homeEv", "bytes": 600}]},
  {"object": "others", "bytes": 100, "count": 3}]}
```

The `bytes` of a row's parts add up to the row's, and the tool fails if they do not. A row lists at most 12 objects. The rest are one last entry, `others`, with their bytes and their `count`.

Each object lists at most 8 of its largest symbols, as `esp-idf-size` names them, each name cut at 256 characters. Symbols are a guide and not a partition: two names may share the same bytes, so they need not add up to their object.

`merged strings` and `linker padding` are made by the tool from no one object, so their `parts` is empty. `no pattern` is made of object files and lists them.

`resources.md` ends with the parts of the 5 largest rows of each region that have any, one folded block for each region, with 3 symbols for each object.

## Library features

The last table is another view of the same bytes: how much of them belongs to a feature of a library, such as page transitions. A feature is found by the names of symbols and object files, so it is approximate. Its rows are in no total: do not add them to a screen's.

## The port file

The tool knows nothing about a program. A port file, `resources.json` beside the port's project, tells it what to count:

| Key | What it holds |
|---|---|
| `project` | Patterns of the program's own object files, as `library.a:file.o`. Each such object must match exactly one screen or one bucket, or the tool fails |
| `regions` | `name`, the linker's `sections`, `capacity` in bytes or `"linker"` for the size the map gives, the `source` of the capacity, and `"equals": "image_size"` for a region that must equal the image size |
| `screens` | `name` and the `objects` patterns of each screen. An object that matches two screens is an error |
| `buckets` | The same for the shared parts of the program |
| `platform` | The same for libraries. The first match wins, so a last pattern `*` takes the rest |
| `features` | `name`, `objects` patterns, and `symbols`: regular expressions searched in the names the linker knows. The first match wins |

A pattern is a shell pattern: `*` stands for any text. A new screen or source file needs a line in the port file. For the watch, the test `resource_report_tools` checks every source of its `main/CMakeLists.txt` against the port file without a build.

Two source files of one name in one library have one name in the linker map, and no pattern can tell them apart. Give their object a bucket of its own, with a name that says so, or rename one of them.
