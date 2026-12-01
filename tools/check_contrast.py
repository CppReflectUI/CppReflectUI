#!/usr/bin/env python3
"""Checks the colour pairs of site/style.css against WCAG 2.2 AA, in the light and the dark theme.

    python3 tools/check_contrast.py          exit 1 for a pair below its minimum

The colours are the custom properties of `:root` and of its dark block, read from the stylesheet.
PAIRS names each text or boundary colour with the ground it sits on and the minimum contrast it
needs: 4.5 for text, 3 for large text (1.4.3), a boundary or a mark that carries meaning, and a
focus ring (1.4.11). A new colour that the pages use as text on a ground goes into PAIRS.
Uses the standard library only.
"""

import pathlib
import re
import sys

STYLE = pathlib.Path(__file__).resolve().parent.parent / "site" / "style.css"

TEXT = 4.5      # WCAG 1.4.3, text
LARGE = 3.0     # WCAG 1.4.3 for large text, and 1.4.11 for a boundary or a mark that carries meaning

# (foreground, ground, minimum, what it is)
PAIRS = [
    ("ink", "bg", TEXT, "body text"),
    ("ink", "panel", TEXT, "body text on a tinted band"),
    ("muted", "bg", TEXT, "secondary text, captions, the mono labels"),
    ("muted", "panel", TEXT, "secondary text on a tinted band"),
    ("accent", "bg", TEXT, "accent text: eyebrows, tags, the labels of the pieces"),
    ("accent", "panel", TEXT, "accent text on a tinted band"),
    ("accent-ink", "accent", TEXT, "text of a primary button"),
    ("ok", "bg", TEXT, "the label Works"),
    ("ok", "panel", TEXT, "the label Works on a tinted band"),
    ("plan", "bg", TEXT, "the label Planned"),
    ("plan", "panel", TEXT, "the label Planned on a tinted band"),
    ("line-strong", "bg", LARGE, "the border of a table, a box and a button"),
    ("accent", "bg", LARGE, "the focus ring and the underline of a link"),
    ("code-ink", "code-bg", TEXT, "code"),
    ("code-c", "code-bg", TEXT, "a comment in code, the caption of a code box"),
    ("code-k", "code-bg", TEXT, "a keyword in code"),
    ("code-s", "code-bg", TEXT, "a string in code"),
    ("code-n", "code-bg", TEXT, "a number in code"),
    ("code-t", "code-bg", TEXT, "a type in code"),
    ("code-e", "code-bg", TEXT, "an error message in code"),
]


def custom_properties(css, block_start):
    """The `--name: value;` pairs of the block that opens at `block_start`."""
    depth, i = 0, css.index("{", block_start)
    start = i + 1
    while True:
        depth += css[i] == "{"
        depth -= css[i] == "}"
        i += 1
        if depth == 0:
            break
    return dict(re.findall(r"--([\w-]+):\s*(#[0-9a-fA-F]{6})\s*;", css[start:i - 1]))


def themes(css):
    """The colours of the light theme, and of the dark theme (the light ones with the dark ones over them)."""
    light = custom_properties(css, css.index(":root"))
    dark_at = css.index("prefers-color-scheme: dark")
    dark = dict(light, **custom_properties(css, css.index(":root", dark_at)))
    return {"light": light, "dark": dark}


def channel(value):
    v = value / 255
    return v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4


def luminance(hex_color):
    r, g, b = (channel(int(hex_color[i:i + 2], 16)) for i in (1, 3, 5))
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def ratio(a, b):
    la, lb = sorted((luminance(a), luminance(b)), reverse=True)
    return (la + 0.05) / (lb + 0.05)


def problems(css=None):
    css = STYLE.read_text(encoding="utf-8") if css is None else css
    found = []
    for theme, colours in themes(css).items():
        for fg, bg, minimum, what in PAIRS:
            if fg not in colours or bg not in colours:
                found.append(f"{theme}: --{fg} or --{bg} is not a colour of site/style.css ({what})")
                continue
            got = ratio(colours[fg], colours[bg])
            if got < minimum:
                found.append(f"{theme}: {what}: --{fg} {colours[fg]} on --{bg} {colours[bg]} is {got:.2f}, needs {minimum}")
    return found


def main():
    found = problems()
    for line in found:
        print(line)
    print(f"{len(PAIRS)} pairs in 2 themes, {len(found)} problems")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
