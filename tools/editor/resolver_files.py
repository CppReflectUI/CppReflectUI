"""The token files that a resolver document of the Design Tokens Format 2025.10 names.

A project whose token file refers to the tokens of another file (crui::tokens_over, docs/tokens.md)
carries a resolver document beside it. The resolver merges its sets and the contexts of its
modifiers in `resolutionOrder`, a later file winning on the same path, and resolves aliases after
the merge (Resolver Module 2025.10, 4.1.6 and 6.3). Each combination of contexts is one ordered
list of files: the documents an alias of each of them is looked up in.

Used by tools/check_tokens.py and tools/editor/generate.py, so that the checks, the editor stubs
and the compiler resolve a reference the same way: in the last file of the list first, then in the
ones before it. "Later wins" for a path in two files gives that order, for an alias of any file of
the list; crui::tokens_over<project, a, b> looks in the project, then a, then b, as a resolver with
the order b, a, project does.
"""

from __future__ import annotations

import itertools
import json
import pathlib

RESOLVER_KEY = "resolutionOrder"


def is_resolver(document: object) -> bool:
    return isinstance(document, dict) and RESOLVER_KEY in document


def _pointer(document: dict, ref: str) -> object:
    """The part of the resolver that a same-document reference such as "#/sets/base" names."""
    at: object = document
    for part in ref[2:].split("/"):
        at = at.get(part.replace("~1", "/").replace("~0", "~")) if isinstance(at, dict) else None
    return at


# Where CppReflectUI's CMake copies Signal's token files in a project's build tree, and where they are in this checkout.
SIGNAL_PREFIX = "cppreflectui/signal/"
SIGNAL_DIR = pathlib.Path(__file__).resolve().parents[2] / "include" / "crui" / "signal"


def _file(base: pathlib.Path, ref: str) -> pathlib.Path:
    """The file a $ref names: beside the resolver, or Signal's file of this checkout for cppreflectui/signal/<name>."""
    beside = (base / ref).resolve()
    if ref.startswith(SIGNAL_PREFIX) and not beside.is_file():
        return (SIGNAL_DIR / ref[len(SIGNAL_PREFIX):]).resolve()
    return beside


def _files(sources: object, base: pathlib.Path) -> list[pathlib.Path]:
    """The files of a list of sources: each {"$ref": "file.json"}; inline tokens name no file."""
    out = []
    for source in sources if isinstance(sources, list) else []:
        ref = source.get("$ref") if isinstance(source, dict) else None
        if isinstance(ref, str) and not ref.startswith("#"):
            out.append(_file(base, ref.split("#", 1)[0]))
    return out


def _item(document: dict, entry: object) -> object:
    if isinstance(entry, dict) and isinstance(entry.get("$ref"), str) and entry["$ref"].startswith("#/"):
        return _pointer(document, entry["$ref"])
    return entry


def permutations(document: dict, path: pathlib.Path) -> list[list[pathlib.Path]]:
    """One ordered list of files for each combination of the contexts of the modifiers."""
    base = path.parent
    steps: list[list[list[pathlib.Path]]] = []
    for entry in document.get(RESOLVER_KEY, []):
        item = _item(document, entry)
        if not isinstance(item, dict):
            continue
        if isinstance(item.get("contexts"), dict):
            steps.append([_files(sources, base) for sources in item["contexts"].values()] or [[]])
        else:
            steps.append([_files(item.get("sources"), base)])
    return [list(itertools.chain.from_iterable(choice)) for choice in itertools.product(*steps)]


def missing_files(document: dict, path: pathlib.Path) -> list[pathlib.Path]:
    """The files the resolver names that do not exist."""
    named = {file for files in permutations(document, path) for file in files}
    return sorted(file for file in named if not file.is_file())


def lookup_order(files: list[pathlib.Path]) -> list[pathlib.Path]:
    """Where an alias of any file of the list is looked up: the last file first."""
    return files[::-1]


def scopes(resolvers: dict[pathlib.Path, dict]) -> dict[pathlib.Path, list[list[pathlib.Path]]]:
    """{token file: [lookup order, one for each combination of contexts that holds it]}."""
    out: dict[pathlib.Path, list[list[pathlib.Path]]] = {}
    for path, document in resolvers.items():
        for files in permutations(document, path):
            for own in files:
                out.setdefault(own, []).append(lookup_order(files))
    return out


def load(path: pathlib.Path) -> object:
    try:
        return json.loads(path.read_text())
    except (OSError, ValueError):
        return None
