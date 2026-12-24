# Text that must not ship

A program can refuse to build when it holds a text of a list: a sample name that the desk's pictures show, an address of a test server, a word a customer must not see.

```cmake
cppreflectui_forbid_text(app forbidden.txt)
```

The check runs after `app` is linked, and fails the build with each text, the section and the offset where it stands. It runs again until it passes. It needs Python 3, and CMake stops without it. `app` may be an executable or a library of any directory of the build, such as the `.elf` of an ESP-IDF project.

## The list

One text per line, as UTF-8. An empty line and a line that starts with `#` are skipped, and `\\`, `\n`, `\t`, `\r` and `\#` are read as in C.

A text is looked for as bytes, anywhere in the program. `WHOLE` counts it only as a whole C string, one that a NUL ends and no printable character precedes, so that `MAIL` is not found in `VOICEMAIL`. A string that the linker shares with the end of a longer one is then not found, nor a `char` array that follows binary data whose last byte happens to be printable, such as a pointer on the ESP32-S3.

In an ELF file only the loaded sections are read, so a name in the debug information is no hit. Any other file is read whole. The tool runs by hand too: `python3 tools/check_no_text.py app.elf --forbidden forbidden.txt --whole`.

## Hits that are not fixed yet

`KNOWN known.txt` names texts that are reported and do not fail the build. The build fails for a known text that is found no more, or that the list does not forbid, so the file cannot go stale.

## A list from the sources

A list of samples that is kept by hand falls behind the code. `tools/list_sample_texts.py` writes it from the sources: a file named `sample_*` is sample code, and so is what stands between the comments `// sample: begin` and `// sample: end`.

```sh
python3 tools/list_sample_texts.py --out sample_texts.txt --samples src --product board --product-skip tests
```

The list holds each string literal of the sample code that the rest of the program does not say too: a title such as `CALENDAR`, which a screen shows as well, is named in a comment of the list and not forbidden. The tool refuses a function named `sample` that stands outside the marks. Sample data with another name has to be marked by its author. Numbers are not text, so an invented number is not found.

The watch of `examples/watch` does this for its board: `ports/esp32s3_amoled_175/watch/CMakeLists.txt` writes the list and checks `watch.elf`, and `known_sample_texts.txt` beside it holds what the image still holds.
