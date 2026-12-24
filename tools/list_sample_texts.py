#!/usr/bin/env python3
"""Writes the list of the sample texts of a program, for tools/check_no_text.py, from its sources.

    python3 tools/list_sample_texts.py --out list.txt --samples <file|dir>... [--product <file|dir>...]
                                       [--skip <name>...]
                                       [--product-skip <name>...]

Sample code is, among the files of --samples, a whole file named sample_*, and the lines between the
comments `// sample: begin` and `// sample: end`. A sample text is a string literal in sample code.
A text that the program also says elsewhere, in the rest of --samples or in --product (which holds no
sample code), is not listed, because a built program holds it for a good reason; the list names each
in a comment.

A literal that is only measured, the operand of sizeof, is in no built program and is not read.

A function whose name says `sample` and that is defined outside sample code is refused: its texts
would be missed. --skip leaves out of --samples the files and directories of those names, such as what
only the desk builds, and --product-skip does the same for --product, such as its tests.
"""

import argparse
import pathlib
import re
import sys

SUFFIXES = (".cpp", ".hpp", ".c", ".h")
SAMPLE_FILE = "sample_"
BEGIN, END = "// sample: begin", "// sample: end"
SIMPLE = {"n": "\n", "t": "\t", "r": "\r", "a": "\a", "b": "\b", "f": "\f", "v": "\v", "\\": "\\", '"': '"', "'": "'",
          "?": "?"}
TOKEN = re.compile(
    r"""(?P<line>//[^\n]*)
      | (?P<block>/\*.*?\*/)
      | (?P<directive>^[ \t]*\#(?:\\\n|[^\n])*)
      | (?:u8|[uUL])?R"(?P<delimiter>[^ ()\\\n]*)\((?P<raw>.*?)\)(?P=delimiter)"
      | (?:u8|[uUL])?"(?P<string>(?:\\.|[^"\\\n])*)"
      | (?P<char>(?:u8|[uUL])?'(?:\\.|[^'\\\n])+')
      | (?P<number>\b\d(?:'?[\w.])*)
      | (?P<word>[A-Za-z_]\w*)
      | (?P<other>\S)
    """,
    re.VERBOSE | re.MULTILINE | re.DOTALL,
)
ESCAPE = re.compile(r"\\(x[0-9a-fA-F]+|u[0-9a-fA-F]{4}|U[0-9a-fA-F]{8}|[0-7]{1,3}|.)", re.DOTALL)
# A definition: a type, a name that says sample, parameters and a brace. A call has no type before it.
SAMPLE_FUNCTION = re.compile(
    r"^[ \t]*(?:(?!return\b|else\b|co_await\b)[\w:<>,&*\[\]]+[ \t\n]+)+(?P<name>\w*sample\w*)\s*"
    r"\([^;{}]*\)[^;{}()=]*\{",
    re.MULTILINE,
)


class SourceError(Exception):
    """The sources cannot be listed; the message says why."""


def decoded(body: str) -> str:
    """The text of the inside of a string literal, up to its first NUL."""
    out, last = bytearray(), 0
    for match in ESCAPE.finditer(body):
        out += body[last:match.start()].encode()
        escape, last = match.group(1), match.end()
        if escape[0] == "x":
            out.append(int(escape[1:], 16) & 0xFF)
        elif escape[0] in "uU":
            out += chr(int(escape[1:], 16)).encode()
        elif escape[0] in "01234567":
            out.append(int(escape, 8) & 0xFF)
        else:
            out += SIMPLE.get(escape, escape).encode()
    out += body[last:].encode()
    return out.split(b"\0")[0].decode(errors="replace")


def tokens(source: str):
    """(kind, match) of each token of the source."""
    for match in TOKEN.finditer(source):
        kind = match.lastgroup
        yield "string" if kind == "raw" else kind, match


def text_of(match: re.Match) -> str:
    """The text of one string literal."""
    raw = match.group("raw")
    return decoded(match.group("string")) if raw is None else raw


def mark_of(kind: str, match: re.Match) -> str:
    """BEGIN or END when the token is that comment, else nothing."""
    text = match.group().rstrip()
    return text if kind == "line" and text in (BEGIN, END) else ""


def marked(source: str, whole_file: bool, name: str):
    """(is sample, kind, match) of each token: the marks are followed, and must take turns."""
    sample = whole_file
    for kind, match in tokens(source):
        mark = mark_of(kind, match)
        if mark and not whole_file:
            if (mark == BEGIN) == sample:
                raise SourceError(f"{name}: '{mark}' out of turn")
            sample = not sample
        yield sample, kind, match
    if sample and not whole_file:
        raise SourceError(f"{name}: '{BEGIN}' with no '{END}'")


def is_measured(before: list[str]) -> bool:
    """Whether a literal after these two tokens is the operand of sizeof."""
    return before[1] == "sizeof" or before == ["sizeof", "("]


def literals(source: str, whole_file: bool, name: str):
    """(text, is sample) of each string literal; literals side by side are one, as the compiler joins them."""
    pieces, found, before = [], [], ["", ""]
    measured = False  # the literal is the operand of sizeof
    for sample, kind, match in marked(source, whole_file, name):
        if kind in ("line", "block"):
            continue
        if kind == "string":
            if not pieces:
                measured = is_measured(before)
            pieces.append((text_of(match), sample))
        elif pieces:
            found += [] if measured else [joined(pieces)]
            pieces = []
        before = [before[1], match.group()]
    if pieces and not measured:
        found.append(joined(pieces))
    return found


def joined(pieces):
    """One literal of the (text, is sample) of the literals that stand side by side."""
    return "".join(text for text, _ in pieces), pieces[0][1]


def unmarked_function(source: str, name: str) -> None:
    """Refuses a function named sample that is defined outside the marks."""
    code = list(source)
    for sample, kind, match in marked(source, False, name):
        if sample or kind in ("line", "block", "string", "directive", "char"):
            code[match.start():match.end()] = re.sub(r"[^\n]", " ", match.group())
    found = SAMPLE_FUNCTION.search("".join(code))
    if found:
        line = source.count("\n", 0, found.start("name")) + 1
        raise SourceError(f"{name}:{line}: {found.group('name')} is sample code by its name: put it between "
                          f"'{BEGIN}' and '{END}', or in a file named {SAMPLE_FILE}*")


def is_read(file: pathlib.Path, root: pathlib.Path, skip) -> bool:
    """Whether a file below `root`, or `root` itself, is a source that no name of `skip` leaves out."""
    below = file.relative_to(root).parts if root.is_dir() else (file.name,)
    return file.suffix in SUFFIXES and file.is_file() and not set(below) & set(skip)


def sources(paths, skip):
    for path in paths:
        if not path.exists():
            raise SourceError(f"there is no {path}")
        files = sorted(path.rglob("*")) if path.is_dir() else [path]
        yield from (file for file in files if is_read(file, path, skip))


def read(file: pathlib.Path) -> str:
    return file.read_text(encoding="utf-8")


def sample_texts(samples, product, skip=(), product_skip=()) -> tuple[list[str], list[str]]:
    """The sample texts that only sample code says, and those that the product says as well."""
    said, elsewhere = set(), set()
    for file in sources(samples, skip):
        whole = file.name.startswith(SAMPLE_FILE)
        if not whole:
            unmarked_function(read(file), str(file))
        for text, sample in literals(read(file), whole, str(file)):
            (said if sample else elsewhere).add(text)
    for file in sources(product, product_skip):
        elsewhere.update(text for text, _ in literals(read(file), False, str(file)))
    said.discard("")
    return sorted(said - elsewhere), sorted(said & elsewhere)


def escaped(text: str) -> str:
    text = text.replace("\\", "\\\\").replace("\n", "\\n").replace("\t", "\\t").replace("\r", "\\r")
    return "\\" + text if text.startswith("#") else text


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--out", required=True, type=pathlib.Path)
    parser.add_argument("--samples", required=True, nargs="+", type=pathlib.Path)
    parser.add_argument("--product", nargs="+", type=pathlib.Path, default=[])
    parser.add_argument("--skip", nargs="+", default=[])
    parser.add_argument("--product-skip", nargs="+", default=[])
    args = parser.parse_args(argv)
    try:
        only, also = sample_texts(args.samples, args.product, args.skip, args.product_skip)
        if not only:
            raise SourceError("the sources hold no sample text, so a check of this list would check nothing")
    except (SourceError, OSError) as error:
        print(f"list_sample_texts: {error}", file=sys.stderr)
        return 1
    lines = ["# Written by tools/list_sample_texts.py.",
             *(f"# also said outside sample code, so not listed: {escaped(text)}" for text in also),
             *map(escaped, only)]
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
