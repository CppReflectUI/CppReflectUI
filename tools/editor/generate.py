#!/usr/bin/env python3
"""Writes the stub headers that let an editor read CppReflectUI code.

    python3 tools/editor/generate.py --reference docs/reference/lvgl-v9.6.0.json --out DIR
        [--scan PROJECT_DIR] [--skip DIR] [--tokens FILE ...] [--real-include DIR]

CppReflectUI is C++26 with reflection, which only GCC 16 compiles. clangd, the language
server behind most editors, cannot parse it. The stubs declare the same public API
as plain C++: clangd then completes the members of `crui::arc({.`, shows what each one
takes, and marks a wrong name in quotes. They are for editors only. GCC still builds
the program from the real headers.

What is written into DIR:

    crui/*.hpp              the hand-written stubs of tools/editor/stubs, copied
    crui/generated.hpp       properties, styles, events and enumerator names (from --reference)
    crui/token_files.hpp     a struct for each design token file
    crui/signal_tokens.hpp   the tokens of the Signal theme
    embed/*.txt            what the editor embeds in place of each token file
    fallback/contracts     the standard header <contracts>, for a library without it
    overlay.yaml           a Clang file overlay: the real headers and the token files
                           lead to the files above
    token_files.txt        the token files that were found, one for each line

Token files are the DTCG files under --scan (a JSON object with a "$value" in it; build
trees, hidden directories and the ones named with --skip are left out) and the ones
named with --tokens.

`cmake/editor.cmake` runs this for a project. Uses the standard library only.
"""

import argparse
import json
import os
import pathlib
import shutil
import sys

import reference_stubs
import resolver_files
import token_stubs

HERE = pathlib.Path(__file__).resolve().parent
STUBS = HERE / "stubs"
FALLBACK = HERE / "fallback"
SIGNAL = HERE.parent.parent / "include" / "crui" / "signal"
LARGEST_TOKEN_FILE = 4 * 1024 * 1024
SKIPPED_DIRECTORIES = {"node_modules", "__pycache__"}


def is_skipped(directory: pathlib.Path, skip: set[pathlib.Path]) -> bool:
    """A hidden directory, a build tree, one that holds other people's packages, or one of `skip`."""
    name = directory.name
    if name.startswith(".") or name in SKIPPED_DIRECTORIES or directory.resolve() in skip:
        return True
    return (directory / "CMakeCache.txt").exists()


def json_files(root: pathlib.Path, skip: set[pathlib.Path]) -> list[pathlib.Path]:
    """Every *.json file under `root`, outside the directories that are skipped."""
    found = []
    for directory, subdirectories, names in os.walk(root):
        here = pathlib.Path(directory)
        subdirectories[:] = sorted(d for d in subdirectories if not is_skipped(here / d, skip))
        found += [here / name for name in sorted(names) if name.endswith(".json")]
    return found


def token_document(path: pathlib.Path) -> bytes | None:
    """The bytes of `path` if it is a design token file, or nothing."""
    try:
        if path.stat().st_size > LARGEST_TOKEN_FILE:
            return None
        data = path.read_bytes()
        return data if token_stubs.is_token_file(json.loads(data)) else None
    except (OSError, ValueError):
        return None


def candidates(scan: list[pathlib.Path], named: list[pathlib.Path], skip: list[pathlib.Path]) -> list[pathlib.Path]:
    """The files that may be token files: the named ones first, then every *.json file found."""
    skipped = {path.resolve() for path in skip}
    return list(named) + [path for root in scan for path in json_files(root, skipped)]


def find_token_files(scan: list[pathlib.Path], named: list[pathlib.Path],
                     skip: list[pathlib.Path] | None = None) -> dict[pathlib.Path, bytes]:
    """The token files of a project, by path: the named ones, and those found by scanning."""
    found = {}
    for path in candidates(scan, named, skip or []):
        data = token_document(path)
        if data is not None:
            found.setdefault(path.absolute(), data)
    for path in named:
        if path.absolute() not in found:
            sys.exit(f"editor stubs: {path} is not a design token file (a JSON object with a \"$value\" in it)")
    return found


def find_resolvers(scan: list[pathlib.Path], skip: list[pathlib.Path] | None = None,
                   named: list[pathlib.Path] | None = None) -> dict[pathlib.Path, dict]:
    """The resolver documents of a project, by path: they say which files a token file refers to. They are
    found by scanning, and beside each token file named on the command line."""
    beside = [path for token in named or [] for path in sorted(token.parent.glob("*.json"))]
    found = {}
    for path in beside + candidates(scan, [], skip or []):
        document = resolver_files.load(path) if path.stat().st_size <= LARGEST_TOKEN_FILE else None
        if resolver_files.is_resolver(document):
            found[path.resolve()] = document
    return found


def referred(token_files: dict[pathlib.Path, bytes], resolvers: dict[pathlib.Path, dict]) -> dict[int, tuple]:
    """By the key of each token file, the documents its aliases may name besides its own: the files of
    the first list of a resolver that holds it, in the order they are looked in."""
    scopes = resolver_files.scopes(resolvers)
    out = {}
    for path, data in token_files.items():
        orders = scopes.get(path.resolve())
        if orders:
            documents = tuple(resolver_files.load(other) for other in orders[0] if other != path.resolve())
            out[token_stubs.key_of(data)] = tuple(d for d in documents if isinstance(d, dict))
    return out


def resolver_stubs(token_files: dict[pathlib.Path, bytes], resolvers: dict[pathlib.Path, dict]) -> list[str]:
    """The stub of each resolver document, with the struct of the last file of its first reading."""
    known = {path.resolve(): data for path, data in token_files.items()}
    known.update({path.resolve(): path.read_bytes() for path in sorted(SIGNAL.glob("*.json"))})
    out = []
    for path, document in sorted(resolvers.items()):
        readings = resolver_files.permutations(document, path)
        last = readings[0][-1].resolve() if readings and readings[0] else None
        out.append(token_stubs.resolver_struct(path.read_bytes(), document, known.get(last)))
    return out


def spellings(path: pathlib.Path) -> list[str]:
    """`path` as CMake wrote it, and with its links resolved: an editor may use either."""
    return list(dict.fromkeys([str(path), str(path.resolve())]))


def overlay(out: pathlib.Path, real_include: pathlib.Path | None, token_files: dict[pathlib.Path, bytes]) -> str:
    """A Clang file overlay: the real headers and the token files lead to the stubs."""
    roots = []
    if real_include is not None:
        roots += [{"name": name, "type": "directory-remap", "external-contents": str(out / "crui")}
                  for name in spellings(real_include / "crui")]
    for path, data in token_files.items():
        marker = out / "embed" / f"{token_stubs.key_of(data):016x}.txt"
        roots += [{"name": name, "type": "file", "external-contents": str(marker)} for name in spellings(path)]
    return json.dumps({"version": 0, "case-sensitive": "false", "roots": roots}, indent=1) + "\n"


def signal_header(files: dict[str, bytes]) -> str:
    """crui/signal_tokens.hpp: the tokens of Signal, which crui/signal.hpp embeds in a real build."""
    lines = [f"/// The struct of the design tokens of Signal's {name} theme.\n"
             f"using signal_{name}_tokens = {token_stubs.struct_name(token_stubs.key_of(data))};"
             for name, data in sorted(files.items())]
    return ("#pragma once\n\n// Written by tools/editor/generate.py from include/crui/signal/*.json. Do not edit.\n\n"
            "#include <crui/token_files.hpp>\n\nnamespace crui::stub {\n\n" + "\n".join(lines) +
            "\n\n}  // namespace crui::stub\n")


def write_if_changed(path: pathlib.Path, text: str) -> None:
    """Writes `text`, unless the file holds it already: an editor reads a changed file again."""
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def copy_stubs(out: pathlib.Path) -> None:
    for source in sorted(STUBS.rglob("*.hpp")):
        write_if_changed(out / source.relative_to(STUBS), source.read_text())
    for source in sorted(FALLBACK.iterdir()):
        write_if_changed(out / "fallback" / source.name, source.read_text())


def write_markers(out: pathlib.Path, token_files: dict[pathlib.Path, bytes]) -> None:
    embed = out / "embed"
    if embed.exists():
        shutil.rmtree(embed)
    for data in token_files.values():
        key = token_stubs.key_of(data)
        write_if_changed(embed / f"{key:016x}.txt", token_stubs.marker(key))


def generate(reference: pathlib.Path, out: pathlib.Path, token_files: dict[pathlib.Path, bytes],
             real_include: pathlib.Path | None, resolvers: dict[pathlib.Path, dict] | None = None) -> None:
    """Writes everything the docstring of this file lists into `out`."""
    signal = {path.stem: path.read_bytes() for path in sorted(SIGNAL.glob("*.json"))}
    said = [(str(path), data) for path, data in token_files.items()]
    said += [(f"Signal's {name} theme", data) for name, data in signal.items()]
    copy_stubs(out)
    write_if_changed(out / "crui" / "generated.hpp",
                     reference_stubs.header(json.loads(reference.read_text()), reference.name))
    write_if_changed(out / "crui" / "token_files.hpp",
                     token_stubs.header(said, referred(token_files, resolvers or {}), resolver_stubs(token_files, resolvers or {})))
    write_if_changed(out / "crui" / "signal_tokens.hpp", signal_header(signal))
    write_markers(out, token_files)
    write_if_changed(out / "overlay.yaml", overlay(out, real_include, token_files))
    write_if_changed(out / "token_files.txt", "".join(f"{path}\n" for path in token_files))


def main(arguments: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Writes the stub headers that let an editor read CppReflectUI code.")
    parser.add_argument("--reference", type=pathlib.Path, required=True, help="docs/reference/lvgl-<version>.json")
    parser.add_argument("--out", type=pathlib.Path, required=True, help="the directory to write into")
    parser.add_argument("--scan", type=pathlib.Path, action="append", default=[],
                        help="a directory to search for design token files")
    parser.add_argument("--skip", type=pathlib.Path, action="append", default=[],
                        help="a directory that is not searched: the build directory, before it has a cache")
    parser.add_argument("--tokens", type=pathlib.Path, nargs="*", default=[], help="design token files")
    parser.add_argument("--real-include", type=pathlib.Path, help="CppReflectUI's include directory, for the overlay")
    options = parser.parse_args(arguments)
    out = options.out.absolute()
    token_files = find_token_files(options.scan, options.tokens, options.skip)
    generate(options.reference, out, token_files, options.real_include, find_resolvers(options.scan, options.skip, options.tokens))
    print(f"editor stubs: {len(token_files)} token files, written to {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
