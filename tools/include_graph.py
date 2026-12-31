#!/usr/bin/env python3
"""The files that a program includes: one resolution of `#include` for the checks of a build.

    tools/check_includes.py, tools/check_fonts.py (and the layout check that will follow)

A program reaches its own headers in two ways: beside the file that names them
(`#include "design.hpp"`), and through an include directory of its target
(`#include "design/design.hpp"` or `<design/design.hpp>` with `target_include_directories`).
A check that follows only the first way never sees what the second reaches, and a check that
looks for something in the files it saw (a font, a header) then passes where it should not. So
this module follows both, and says which includes it could not resolve:

    include_graph.files_of(sources, include_dirs)  ->  (files, unresolved)

`unresolved` holds `(file, line, name)` for each quoted include that no directory has. A file
of CppReflectUI (`<crui/...>`), of LVGL and of the standard library is not the program's and is left
out without a word; an angle include is followed only where an include directory has it.
So is a file of a dependency: one found through a directory given as `--dependency dir` (the
build gives the include directories of every target that is not the program's own this way,
cmake/check_includes.cmake), and one that a package manager fetched (a path through CMake's `_deps` or ESP-IDF's
`managed_components`). A
dependency names files inside `#if` that are not there, such as LVGL's `lv_conf.h` and the ports
of FreeRTOS, and a warning about each is noise that hides the one about the program's own header.
`warn(unresolved)` prints them, one line each, so that a check never reads a missing file as an
empty one. Uses the standard library only.
"""

import pathlib
import re
import sys

INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)
COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)
# Headers that are never the program's own.
NOT_THE_PROGRAMS = ("crui/", "lvgl/")
# The directories a package manager fills, CMake's FetchContent and ESP-IDF's component manager: a file
# under one is not the program's either.
FETCHED = {"_deps", "managed_components"}


def without_comments(text: str) -> str:
    """The text without its comments, with the same lines."""
    return COMMENT.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), text)


def includes_of(text: str) -> list[tuple[int, str, str]]:
    """Each include of `text` outside comments: its line, `<` or `"`, and its name."""
    code = without_comments(text)
    return [(code.count("\n", 0, m.start()) + 1, m.group(1), m.group(2)) for m in INCLUDE.finditer(code)]


def resolve(name: str, kind: str, from_file: pathlib.Path, include_dirs: list[pathlib.Path]) -> pathlib.Path | None:
    """The file that `#include kind name` names in `from_file`, or None."""
    candidates = [from_file.parent] if kind == '"' else []
    for directory in candidates + list(include_dirs):
        found = directory / name
        if found.is_file():
            return found.resolve()
    return None


def is_the_programs(found: pathlib.Path, theirs: list[pathlib.Path]) -> bool:
    """Whether a file an include resolved to is read: not one the build fetched, and not one under a
    dependency's directory."""
    return FETCHED.isdisjoint(found.parts) and not any(found.is_relative_to(directory) for directory in theirs)


def includes_from(path: pathlib.Path, dirs: list[pathlib.Path]):
    """Each include of a file that may be the program's: (its line, its kind, its name, the file or None)."""
    for line, kind, name in includes_of(path.read_text(errors="replace")):
        if not name.startswith(NOT_THE_PROGRAMS):
            yield line, kind, name, resolve(name, kind, path, dirs)


def resolved(paths: list[pathlib.Path]) -> list[pathlib.Path]:
    return [path.resolve() for path in paths]


def files_of(
    sources: list[pathlib.Path], include_dirs: list[pathlib.Path], dependencies: list[pathlib.Path] = ()
) -> tuple[list[pathlib.Path], list[tuple[pathlib.Path, int, str]]]:
    """`sources` and every file of the program they include, each once, and the includes not resolved.
    An include is looked for in `dependencies` too, and a file found there is not read. A source that
    lies there is in the result, and its includes are not followed."""
    seen: dict[pathlib.Path, None] = {}
    unresolved: list[tuple[pathlib.Path, int, str]] = []
    theirs, todo = resolved(dependencies), resolved(sources)
    while todo:
        path = todo.pop(0)
        if path in seen or not path.is_file():
            continue
        seen[path] = None
        if not is_the_programs(path, theirs):
            continue  # a source of a dependency is kept for what it defines; what it includes is its own
        for line, kind, name, found in includes_from(path, [*include_dirs, *dependencies]):
            if found is None:
                unresolved += [(path, line, name)] if kind == '"' else []
            elif is_the_programs(found, theirs):
                todo.append(found)
    return list(seen), unresolved


def warn(unresolved: list[tuple[pathlib.Path, int, str]], tool: str) -> None:
    """One line on stderr for each include that no directory resolved."""
    for path, line, name in unresolved:
        print(
            f'{path}:{line}: warning: {tool} could not find the include "{name}" beside the file or in an include '
            "directory of the target, so what it holds is not checked",
            file=sys.stderr,
        )


def split_flag(args: list[str], flag: str, joined: bool) -> tuple[list[pathlib.Path], list[str]]:
    """The directories that follow `flag` in a command line (and those written onto it, when `joined`), and
    the rest."""
    dirs: list[pathlib.Path] = []
    rest: list[str] = []
    it = iter(args)
    for arg in it:
        if arg == flag:
            dirs.append(pathlib.Path(next(it)))
        elif joined and arg.startswith(flag):
            dirs.append(pathlib.Path(arg[len(flag):]))
        else:
            rest.append(arg)
    return dirs, rest


def split_include_dirs(args: list[str]) -> tuple[list[pathlib.Path], list[str]]:
    """The `-I dir` and `-Idir` arguments of a command line, and the rest."""
    return split_flag(args, "-I", joined=True)


def split_dependency_dirs(args: list[str]) -> tuple[list[pathlib.Path], list[str]]:
    """The `--dependency dir` arguments of a command line, and the rest."""
    return split_flag(args, "--dependency", joined=False)
