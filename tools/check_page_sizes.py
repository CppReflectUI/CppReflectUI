#!/usr/bin/env python3
"""Fails when a list of widget sizes (lib/page_memory/page_sizes_*.cpp) and the widgets of its LVGL version differ."""

import json
import pathlib
import re
import sys

# Each list and the reference data of its version.
LISTS = {"page_sizes_v9_6.cpp": "lvgl-v9.6.0.json", "page_sizes_v10.cpp": "lvgl-v10-pin.json"}
# The base widget: a list needs it, and the reference data names it as no factory of its own.
BASE = {"obj"}


def problems(listed, widgets, name):
    found = [f"{name}: no size for the widget '{w}'" for w in sorted(widgets - listed)]
    return found + [f"{name}: '{w}' is no widget of this LVGL version" for w in sorted(listed - widgets - BASE)]


def main():
    root = pathlib.Path(__file__).resolve().parent.parent
    found = []
    for header, reference in LISTS.items():
        text = (root / "lib/page_memory" / header).read_text()
        listed = set(re.findall(r'^    \{"(\w+)",', text, re.M))
        widgets = set(json.loads((root / "docs/reference" / reference).read_text())["widgets"])
        found += problems(listed, widgets, header)
    print("\n".join(found) or f"{len(LISTS)} lists of widget sizes, 0 problems")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
