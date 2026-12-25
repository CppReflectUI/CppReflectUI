#!/usr/bin/env python3
"""Fails when an object file calls an allocation function at a place nobody listed
(cmake/check_allocations.cmake).

    python3 tools/check_allocations.py --nm nm --known allocations.txt <object or archive>...
    python3 tools/check_allocations.py --nm nm --known allocations.txt --update <object or archive>...

A site is an object file and an allocation function that it refers to and does not define, as nm says.
The object is named by its source file (main.cpp for main.cpp.o and main.cpp.obj). The known file holds
one site a line, sorted:

    <object> <function>: <why it allocates there>

"*" as the object covers every object. A line that starts with # is a comment. A site that is not listed
fails, a listed one that no longer occurs fails too, and so does a reason that starts with TODO.
--update writes the file again: it keeps the reasons, drops the lines that no longer occur and adds each
new site with "TODO say why". The comments are kept at the top.

Only direct calls are seen: what a called function allocates (lv_label_create, or a function of a library
that is not among the files) is no site. Uses the standard library only.
"""

import argparse
import pathlib
import re
import subprocess
import sys

# The families of functions that allocate. A function that only frees or reads a heap is in none.
FAMILIES = {
    "the C heap": (
        "malloc", "calloc", "realloc", "reallocarray", "reallocf", "aligned_alloc", "memalign", "posix_memalign",
        "valloc", "pvalloc", "strdup", "strndup", "wcsdup", "asprintf", "vasprintf", "getline", "getdelim",
        "_malloc_r", "_calloc_r", "_realloc_r", "_memalign_r", "_strdup_r"),
    "the C++ heap, in all its forms": ("operator new", "operator new[]"),
    "LVGL's heap": (
        "lv_malloc", "lv_malloc_zeroed", "lv_zalloc", "lv_calloc", "lv_realloc", "lv_reallocf", "lv_strdup",
        "lv_strndup"),
    "ESP-IDF's heap": (
        "heap_caps_malloc", "heap_caps_calloc", "heap_caps_realloc", "heap_caps_aligned_alloc",
        "heap_caps_aligned_calloc", "heap_caps_malloc_prefer", "heap_caps_calloc_prefer",
        "heap_caps_realloc_prefer", "heap_caps_malloc_default", "heap_caps_realloc_default"),
    "a FreeRTOS object made on the heap": (
        "xTaskCreate", "xTaskCreatePinnedToCore", "xTaskCreateWithCaps", "xTaskCreatePinnedToCoreWithCaps",
        "xQueueGenericCreate", "xQueueCreateWithCaps", "xQueueCreateMutex", "xQueueCreateCountingSemaphore",
        "xQueueCreateSet", "xSemaphoreCreateGenericWithCaps", "xStreamBufferGenericCreate",
        "xStreamBufferGenericCreateWithCaps", "xTimerCreate", "xEventGroupCreate", "xEventGroupCreateWithCaps"),
}
FAMILY_OF = {name: family for family, names in FAMILIES.items() for name in names}

ANY_OBJECT = "*"
NOT_SAID = "TODO say why"
# "[archive:]object: [address] type name"; only an undefined symbol has no address.
UNDEFINED = re.compile(r"^(?P<where>.+?):\s+[Uwv]\s+(?P<name>.+)$")
OPERATOR_NEW = re.compile(r"^operator new(\[\])?(?=\()")
SITE = re.compile(r"^(?P<object>\S+) (?P<function>.+?): (?P<reason>.*\S)\s*$")


class CheckError(Exception):
    """The files or the known file cannot be read as what they should be; the message says why."""


def allocating(name: str) -> str | None:
    """The function of a family that the symbol `name` is, or None. Mach-O puts a _ before a C name."""
    new = OPERATOR_NEW.match(name)
    if new:
        return new.group(0)
    return next((candidate for candidate in (name, name.removeprefix("_")) if candidate in FAMILY_OF), None)


def object_of(where: str) -> str:
    """main.cpp for /build/main.cpp.o and for libmain.a:main.cpp.obj."""
    name = re.split(r"[/\\:(]", where.rstrip(")"))[-1]
    return re.sub(r"\.(o|obj)$", "", name)


def sites_of(listing: str) -> set[tuple[str, str]]:
    """The sites in the output of nm -C -A."""
    if "__gnu_lto_slim" in listing:
        raise CheckError("an object holds only GCC's LTO code, so nm sees none of its calls: "
                         "give gcc-nm, or add -ffat-lto-objects")
    sites = set()
    for line in listing.splitlines():
        found = UNDEFINED.match(line)
        function = found and allocating(found["name"].strip())
        if function:
            sites.add((object_of(found["where"]), function))
    return sites


def listing_of(nm: str, files: list[str]) -> str:
    run = subprocess.run([nm, "-C", "-A", *files], capture_output=True, text=True, errors="replace")
    if run.returncode:
        raise CheckError(f"{nm} failed: {run.stderr.strip()}")
    return run.stdout


def parse_line(line: str, known: dict) -> None:
    found = SITE.match(line)
    if not found:
        raise CheckError(f"not '<object> <function>: <reason>': {line!r}")
    site = found["object"], found["function"]
    if site[1] not in FAMILY_OF:
        raise CheckError(f"{site[1]} is no allocation function of this check: {line!r}")
    if site in known:
        raise CheckError(f"listed twice: {site[0]} {site[1]}")
    known[site] = found["reason"]


def read_known(text: str) -> tuple[dict, list[str]]:
    """The reasons by site, and the comment lines."""
    known, comments = {}, []
    for line in text.splitlines():
        if line.startswith("#"):
            comments.append(line)
        elif line.strip():
            parse_line(line, known)
    return known, comments


def line_of(site: tuple[str, str], known: dict) -> tuple[str, str]:
    """The line of the known file that lists `site`: its own, or else the line of every object."""
    return site if site in known else (ANY_OBJECT, site[1])


def compare(sites: set, known: dict) -> tuple[list, list]:
    """The sites that are not listed, and the lines that no longer occur."""
    used = {line_of(site, known) for site in sites}
    new = sorted(site for site in sites if line_of(site, known) not in known)
    stale = sorted(line for line in known if line not in used)
    return new, stale


def failures(sites: set, known: dict, file: str) -> list[str]:
    new, stale = compare(sites, known)
    unsaid = sorted(site for site, reason in known.items() if reason.startswith("TODO"))
    out = [f"{name} calls {function} ({FAMILY_OF[function]}) and {file} does not list it: "
           f"make it static storage, or list it in {file} with its reason: \"{name} {function}: <why>\""
           for name, function in new]
    out += [f"{file} lists \"{name} {function}\", which occurs no more: remove the line" for name, function in stale]
    out += [f"{file}: \"{name} {function}\" has no reason yet: say why it allocates there"
            for name, function in unsaid]
    return out


def updated(sites: set, known: dict, comments: list[str]) -> str:
    """The known file again: the lines that still occur with their reasons, and the new sites."""
    new, stale = compare(sites, known)
    lines = {site: reason for site, reason in known.items() if site not in stale}
    lines.update(dict.fromkeys(new, NOT_SAID))
    entries = sorted(f"{name} {function}: {reason}" for (name, function), reason in lines.items())
    return "".join(f"{line}\n" for line in comments + entries)


def arguments(argv) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("files", nargs="+", help="object files and archives")
    parser.add_argument("--nm", required=True, help="the nm of the compiler that made the files")
    parser.add_argument("--known", required=True, type=pathlib.Path)
    parser.add_argument("--update", action="store_true", help="write the known file again")
    parser.add_argument("--stamp", type=pathlib.Path, help="a file to write when nothing fails")
    return parser.parse_args(argv)


def check(args: argparse.Namespace) -> int:
    sites = sites_of(listing_of(args.nm, args.files))
    # --update may make the file; a check needs it.
    text = "" if args.update and not args.known.exists() else args.known.read_text(encoding="utf-8")
    known, comments = read_known(text)
    if args.update:
        args.known.write_text(updated(sites, known, comments), encoding="utf-8")
        return 0
    found = failures(sites, known, str(args.known))
    for line in found:
        print(f"check_allocations: {line}", file=sys.stderr)
    if found:
        return 1
    if args.stamp:
        args.stamp.parent.mkdir(parents=True, exist_ok=True)
        args.stamp.write_text("")
    return 0


def main(argv=None) -> int:
    args = arguments(argv)
    try:
        return check(args)
    except (CheckError, OSError, ValueError) as error:
        print(f"check_allocations: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
