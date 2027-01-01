#!/usr/bin/env python3
"""Checks that every font and every picture that a program names has a file that defines it.

    python3 tools/check_fonts.py [-I dir ...] main.cpp screens.hpp font_title.cpp ...
    python3 tools/check_fonts.py --defined text.body --defined-image espresso-72 main.cpp

A file that styles with crui::font_of<"text.title"> holds the address of an object that another
file defines (include/crui/look.hpp). A program that names a font and has no file that defines it
fails at the link, with the mangled name of a variable template. This check says it first, where
the font is named:

    screens.hpp:12: the font 'text.title' has no file that draws it. Add font_text_title.cpp with
    template <> const crui::drawn_font crui::font_object<"text.title"> = crui::draw<"text.title">(type);

The files are the sources of one program and the files they include, beside the file that names
them or through an include directory (-I dir, as the target has them: tools/include_graph.py). An
include that no directory resolves is a warning on stderr, never read as a file without fonts. Comments and
strings are not read, so a name in a comment or in a text is no use. --defined NAME says that a
library that the program links draws that font (the property CPPREFLECTUI_FONTS of a target): `text.title`, or
`text.title@crui::signal::type_design` for a font of another design.

A picture is the same: crui::image_of<"espresso-72"> names an object that one file defines
(include/crui/image.hpp), and the message names the file to add:

    screens.hpp:14: the picture 'espresso-72' has no file that defines it. Add image_espresso_72.cpp with
    template <> const crui::decoded_image crui::image_object<"espresso-72"> = *crui::image_file<espresso_72_png>;

--defined-image NAME says that a library that the program links defines that picture (the property
CPPREFLECTUI_IMAGES of a target). --no-fonts and --no-images leave one kind out (CPPREFLECTUI_CHECK_FONTS,
CPPREFLECTUI_CHECK_IMAGES).

--build STAMP DEPFILE [-I dir ...] sources... is the form a build runs (cmake/check_fonts.cmake): it writes
STAMP when all is well, and DEPFILE, so that the check runs again only when a file changes.
Exits with 1 if a font is missing. Uses the standard library only.
"""

import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import include_graph  # noqa: E402

# A font of the project is named by its token alone; a font of another design adds the design
# (crui::font_of<"text.title", crui::signal::type_design>), and is told apart by it.
USE = re.compile(r'\bfont_of\s*<\s*"([^"]+)"\s*(?:,\s*([\w:]+)\s*)?>')
DEFINITION = re.compile(r'\bfont_object\s*<\s*"([^"]+)"\s*(?:,\s*([\w:]+)\s*)?>\s*=')
IMAGE_USE = re.compile(r'\bimage_of\s*<\s*"([^"]+)"\s*>')
IMAGE_DEFINITION = re.compile(r'\bimage_object\s*<\s*"([^"]+)"\s*>\s*=')
COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)
PLACEHOLDER = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'')


def key_of(name: str, design: str | None) -> str:
    """The name of a font as --defined and the messages write it: text.title, or text.title@design."""
    return f"{name}@{design}" if design else name


def file_name_of(font: str, prefix: str = "font_") -> str:
    """font_text_title.cpp for 'text.title'; image_espresso_72.cpp for an image 'espresso-72'."""
    return prefix + re.sub(r"[^A-Za-z0-9]+", "_", font) + ".cpp"


def symbol_of(name: str) -> str:
    """espresso_72 for 'espresso-72': a name for the embedded file in the message."""
    return re.sub(r"[^A-Za-z0-9]+", "_", name)


def without_comments(text: str) -> str:
    return COMMENT.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), text)


def program_files(
    sources: list[pathlib.Path], include_dirs: list[pathlib.Path] = (), dependencies: list[pathlib.Path] = ()
) -> list[pathlib.Path]:
    """The sources and the files they include, beside them or through an include directory. A file found
    through a directory of `dependencies` is not the program's."""
    files, unresolved = include_graph.files_of(sources, list(include_dirs), list(dependencies))
    include_graph.warn(unresolved, "check_fonts.py")
    return files


def missing_fonts(files: list[pathlib.Path], defined: set[str]) -> list[str]:
    """One message for each name that is used and defined nowhere, at its first use."""
    uses: dict[str, tuple[pathlib.Path, int]] = {}
    for path in files:
        text = without_comments(path.read_text(errors="replace"))
        defined |= {key_of(*m) for m in DEFINITION.findall(text)}
        for match in USE.finditer(text):
            key = key_of(match.group(1), match.group(2))
            uses.setdefault(key, (path, text.count("\n", 0, match.start()) + 1))
    out = []
    for key, (path, line) in uses.items():
        if key in defined:
            continue
        name, _, design = key.partition("@")
        if design:
            out.append(
                f"{path.name}:{line}: the font '{name}' of the design {design} has no file that draws it. Link the library "
                f"that draws it, or add {file_name_of(name)} with template <> const crui::drawn_font "
                f'crui::font_object<"{name}", {design}> = crui::draw<"{name}", {design}>(type);'
            )
            continue
        out.append(
            f"{path.name}:{line}: the font '{name}' has no file that draws it. Add {file_name_of(name)} with "
            f'template <> const crui::drawn_font crui::font_object<"{name}"> = crui::draw<"{name}">(type);'
        )
    return out


def missing_images(files: list[pathlib.Path], defined: set[str]) -> list[str]:
    """One message for each picture that is named and defined nowhere, at its first use."""
    uses: dict[str, tuple[pathlib.Path, int]] = {}
    for path in files:
        text = without_comments(path.read_text(errors="replace"))
        defined |= set(IMAGE_DEFINITION.findall(text))
        for match in IMAGE_USE.finditer(text):
            uses.setdefault(match.group(1), (path, text.count("\n", 0, match.start()) + 1))
    return [
        f"{path.name}:{line}: the picture '{name}' has no file that defines it. Add {file_name_of(name, 'image_')} with "
        f'template <> const crui::decoded_image crui::image_object<"{name}"> = *crui::image_file<{symbol_of(name)}_png>;'
        for name, (path, line) in uses.items()
        if name not in defined
    ]


def main(argv: list[str]) -> int:
    args = argv[1:]
    defined: set[str] = set()
    defined_images: set[str] = set()
    fonts = images = True
    stamp = depfile = None
    while args and args[0].startswith("--"):
        flag = args.pop(0)
        if flag == "--defined":
            defined.add(args.pop(0))
        elif flag == "--defined-image":
            defined_images.add(args.pop(0))
        elif flag == "--no-fonts":
            fonts = False
        elif flag == "--no-images":
            images = False
        elif flag == "--build":
            stamp, depfile = args.pop(0), args.pop(0)
        else:
            print(f"unknown option {flag}", file=sys.stderr)
            return 2
    dependencies, args = include_graph.split_dependency_dirs(args)
    include_dirs, args = include_graph.split_include_dirs(args)
    files = program_files([pathlib.Path(a) for a in args], include_dirs, dependencies)
    problems = (missing_fonts(files, defined) if fonts else []) + (missing_images(files, defined_images) if images else [])
    for problem in problems:
        print(problem)
    if problems:
        return 1
    if stamp:
        pathlib.Path(stamp).parent.mkdir(parents=True, exist_ok=True)
        pathlib.Path(stamp).write_text("")
        # The graph decides which files are read, so a change of it checks again.
        inputs = [*files, pathlib.Path(include_graph.__file__).resolve()]
        pathlib.Path(depfile).write_text(f"{stamp}: " + " ".join(str(f).replace(" ", "\\ ") for f in inputs) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
