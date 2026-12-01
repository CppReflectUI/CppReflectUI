#!/usr/bin/env python3
"""What every page of the site says about itself to search engines, link previews and agents.

    import site_meta
    site_meta.head("status.html", "Status: CppReflectUI", "What works today ...")

One place for the facts that the pages repeat: the address of the site, the repository, the
description of the project as structured data (schema.org `SoftwareSourceCode`), the picture of a
link preview and the sentence that says the project is not LVGL's. tools/docs.py and
tools/cost_page.py write the head of their pages with `head`; the hand-written pages of site/ carry
the same tags, and tools/check_site.py compares each page with these values.

Uses the standard library only.
"""

import html
import json
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
CONFIG = json.loads((ROOT / "docs" / "docs.json").read_text(encoding="utf-8"))
SITE = CONFIG["site"]              # https://cppreflectui.github.io/, with the slash at the end
REPOSITORY = CONFIG["repository"]
NAME = "CppReflectUI"
TAGLINE = "A C++26 UI framework for LVGL: reflection, design tokens, checked by the compiler."
# The picture of a link preview: a page of the site's own, so that the preview needs nothing else.
PREVIEW = "media/port-slint-printer.png"
# Every page's footer says this, word for word (decision of 2026-11-30 at the rename).
DISCLAIMER = "an independent project, not affiliated with or endorsed by LVGL"
AGENT_INDEX = "llms.txt"


def url(path: str) -> str:
    """The address of a page of the site, from its path inside site/ (`docs/state.html`)."""
    return SITE + ("" if path == "index.html" else path)


def software() -> dict:
    """The project as schema.org structured data. A page may add keys, never change these."""
    return {
        "@type": "SoftwareSourceCode",
        "name": NAME,
        "description": TAGLINE,
        "url": SITE,
        "codeRepository": REPOSITORY,
        "programmingLanguage": "C++",
        "runtimePlatform": "LVGL",
        "license": "https://opensource.org/licenses/MIT",
        "keywords": ["C++26", "reflection", "LVGL", "embedded UI", "design tokens", "microcontroller"],
    }


def structured(path: str, title: str, description: str) -> dict:
    """The JSON-LD of a page that is not the overview: the page, and the project it is part of."""
    page = {"@type": "TechArticle", "headline": title, "description": description, "url": url(path),
            "about": {"@id": SITE + "#software"}}
    return {"@context": "https://schema.org", "@graph": [dict(software(), **{"@id": SITE + "#software"}), page]}


def head(path: str, title: str, description: str) -> str:
    """The tags of a page's head after its description: canonical, Open Graph, Twitter, JSON-LD.

    `title` and `description` are plain text; they are escaped here.
    """
    t, d, u = (html.escape(v, quote=True) for v in (title, description, url(path)))
    data = json.dumps(structured(path, title, description), ensure_ascii=False).replace("</", "<\\/")
    return "\n".join([
        f'<link rel="canonical" href="{u}">',
        f'<meta property="og:type" content="website">',
        f'<meta property="og:site_name" content="{NAME}">',
        f'<meta property="og:title" content="{t}">',
        f'<meta property="og:description" content="{d}">',
        f'<meta property="og:url" content="{u}">',
        f'<meta property="og:image" content="{SITE}{PREVIEW}">',
        '<meta name="twitter:card" content="summary_large_image">',
        f'<script type="application/ld+json">{data}</script>',
    ])


def footer_note(root: str) -> str:
    """The links every footer carries for agents: the index of the documentation as Markdown."""
    return f'<a href="{root}{AGENT_INDEX}">For AI agents: llms.txt</a>'
