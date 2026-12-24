#!/usr/bin/env python3
"""Fails when a built program or object file holds a text it must not ship (cmake/forbid_text.cmake).

    python3 tools/check_no_text.py <file>... --forbidden texts.txt [--whole] [--known known.txt]

A list is one text per line, as UTF-8 bytes. An empty line and a line that starts with # are skipped;
\\\\, \\n, \\t, \\r and \\# are read as in C. A text is looked for as bytes, anywhere. With --whole it
counts only as a whole C string: a NUL follows it and no printable character stands before it, so
that MAIL is not found in VOICEMAIL.

Of an ELF file only the sections that are loaded and hold bytes are searched, so a name in the debug
information is no hit. Any other file is searched whole.

A text of --known is reported and does not fail: it is a hit that is not fixed yet. It fails when it
is found no more, or when the forbidden list does not have it, so the list cannot go stale.
"""

import argparse
import pathlib
import re
import struct
import sys

ESCAPES = {"\\": "\\", "n": "\n", "t": "\t", "r": "\r", "#": "#"}
ELF_MAGIC = b"\x7fELF"
SHT_NOBITS = 8
SHF_ALLOC = 0x2
# The printable characters of ASCII: one before a text makes it the tail of a longer one.
PRINTABLE = range(0x20, 0x7F)


class ListError(Exception):
    """A list or a file cannot be read as what it should be; the message says why."""


def unescaped(line: str) -> str:
    def one(match: re.Match) -> str:
        if match.group(1) not in ESCAPES:
            raise ListError(f"an unknown escape \\{match.group(1)} in the line {line!r}")
        return ESCAPES[match.group(1)]

    return re.sub(r"\\(.?)", one, line)


def read_list(path: pathlib.Path) -> list[str]:
    lines = path.read_text(encoding="utf-8").split("\n")
    return [unescaped(line) for line in lines if line and not line.startswith("#")]


def section_headers(data: bytes):
    """The headers of the sections of an ELF file, and the offset of their names."""
    wide, order = data[4] == 2, "<" if data[5] == 1 else ">"
    at, form, counts = (40, "Q", 58) if wide else (32, "I", 46)
    table = struct.unpack_from(order + form, data, at)[0]
    size, count, names = struct.unpack_from(order + "HHH", data, counts)
    if not table or not count:
        raise ListError("an ELF file with no section table")
    header = order + ("IIQQQQIIQQ" if wide else "IIIIIIIIII")
    headers = [struct.unpack_from(header, data, table + i * size) for i in range(count)]
    return headers, headers[names][4]


def elf_sections(data: bytes):
    """(name, offset, size) of each section of an ELF file that is loaded and holds bytes."""
    headers, strings = section_headers(data)
    for name, kind, flags, _, offset, length, *_ in headers:
        if flags & SHF_ALLOC and kind != SHT_NOBITS:
            end = data.index(b"\0", strings + name)
            yield data[strings + name:end].decode(errors="replace"), offset, length


def parts(data: bytes):
    """(name of the part, its offset in the file, its bytes) of what of a file is searched."""
    if not data.startswith(ELF_MAGIC):
        yield "", 0, data
        return
    for name, offset, length in elf_sections(data):
        yield name, offset, data[offset:offset + length]


def is_whole(data: bytes, at: int, length: int) -> bool:
    starts = at == 0 or data[at - 1] not in PRINTABLE
    return starts and data[at + length:at + length + 1] in (b"\0", b"")


def first_place(data: bytes, text: bytes, whole: bool) -> int:
    """Where `text` first stands in `data`, or -1."""
    at = data.find(text)
    while at >= 0 and whole and not is_whole(data, at, len(text)):
        at = data.find(text, at + 1)
    return at


def hits(data: bytes, texts: list[str], whole: bool):
    """(text, part, offset in the file) of the first place of each text in each part."""
    for name, base, part in parts(data):
        for text in texts:
            at = first_place(part, text.encode(), whole)
            if at >= 0:
                yield text, name, base + at


def where(path: pathlib.Path, text: str, part: str, offset: int) -> str:
    place = f" in {part}" if part else ""
    return f"{path}: the text {text!r}{place} at offset {offset:#x}"


def check(files, forbidden: list[str], known: list[str], whole: bool) -> tuple[list[str], list[str]]:
    """The failures and the reports of the files."""
    if "" in forbidden:
        raise ListError("an empty text is in every file")
    failures, reports, found = [], [], set()
    for path in files:
        for text, part, offset in hits(path.read_bytes(), forbidden, whole):
            found.add(text)
            line = where(path, text, part, offset)
            (reports if text in known else failures).append(line)
    for text in known:
        if text not in forbidden:
            failures.append(f"the known text {text!r} is not forbidden: take it out of the known list")
        elif text not in found:
            failures.append(f"the known text {text!r} is found no more: take it out of the known list")
    return failures, reports


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("files", nargs="+", type=pathlib.Path)
    parser.add_argument("--forbidden", required=True, type=pathlib.Path)
    parser.add_argument("--known", type=pathlib.Path)
    parser.add_argument("--whole", action="store_true", help="only a whole C string counts")
    parser.add_argument("--stamp", type=pathlib.Path, help="a file to write when nothing fails")
    args = parser.parse_args(argv)
    try:
        known = read_list(args.known) if args.known else []
        failures, reports = check(args.files, read_list(args.forbidden), known, args.whole)
    except (ListError, OSError, ValueError, struct.error) as error:
        print(f"check_no_text: {error}", file=sys.stderr)
        return 2
    for line in reports:
        print(f"check_no_text: known, not fixed yet: {line}")
    for line in failures:
        print(f"check_no_text: {line}", file=sys.stderr)
    if failures:
        return 1
    if args.stamp:
        args.stamp.parent.mkdir(parents=True, exist_ok=True)
        args.stamp.write_text("")
    return 0


if __name__ == "__main__":
    sys.exit(main())
