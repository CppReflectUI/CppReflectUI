#!/usr/bin/env python3
"""Checks the website: every local link, asset and anchor resolves, every image
has alt text, nothing is loaded from another site, and every marked number is the one
tools/page_numbers.py writes (README.md and docs/ too).

It also checks what the site tells crawlers and agents: every page has its canonical
address, link-preview tags and JSON-LD that describes the project as tools/site_meta.py
does, and a footer that links llms.txt and says the project is not LVGL's; robots.txt
admits every crawler and names the sitemap; the sitemap lists every page and nothing else.

    python3 tools/check_site.py

Uses the standard library only. Exits with 1 and a list of problems if any.
"""

import json
import pathlib
import re
import sys
import xml.etree.ElementTree as ElementTree
from html.parser import HTMLParser

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import docs  # noqa: E402
import check_contrast  # noqa: E402
import page_numbers  # noqa: E402
import site_meta  # noqa: E402

SITE = pathlib.Path(__file__).resolve().parent.parent / "site"

# Attributes that make the browser fetch something for the page itself.
LOADS = {("img", "src"), ("script", "src"), ("link", "href"), ("source", "src"),
         ("source", "srcset"), ("video", "src"), ("video", "poster"), ("iframe", "src")}
# A <link> fetches only for these relations. A canonical or an alternate address only names a page.
FETCHING_RELS = {"stylesheet", "icon", "preload", "modulepreload", "manifest", "apple-touch-icon", "prefetch"}


def loads(tag, attribute, rel=""):
    """Whether the browser fetches this attribute's address for the page itself."""
    if tag == "link":
        return bool(set(rel.lower().split()) & FETCHING_RELS)
    return (tag, attribute) in LOADS or attribute == "data-src"


class Page(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids = set()
        self.refs = []      # (tag, attribute, value, rel)
        self.problems = []
        self.no_script = 0  # depth inside <noscript>
        self.headings = []   # the level of each <h1> to <h6>, in order
        self.navs = []       # whether each <nav> has a non-blank aria-label
        self.tables = []     # whether each <div class="table"> has tabindex="0": -1, empty or another value leaves the keyboard out
        self.canonical = None
        self.meta = {}       # name or property -> content
        self.data = []       # the text of each <script type="application/ld+json">
        self.footer = {"hrefs": [], "text": ""}
        self._in_data = False
        self._in_footer = 0

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        if len(tag) == 2 and tag[0] == "h" and tag[1] in "123456":
            self.headings.append(int(tag[1]))
        if tag == "nav":
            self.navs.append(bool((a.get("aria-label") or "").strip()))
        if tag == "div" and "table" in (a.get("class") or "").split():
            self.tables.append((a.get("tabindex") or "").strip() == "0")
        if tag == "link" and a.get("rel") == "canonical":
            self.canonical = a.get("href")
        if tag == "meta" and (a.get("name") or a.get("property")):
            self.meta[a.get("name") or a.get("property")] = a.get("content") or ""
        if tag == "script" and a.get("type") == "application/ld+json":
            self._in_data = True
            self.data.append("")
        if tag == "footer":
            self._in_footer += 1
        if self._in_footer and tag == "a" and a.get("href"):
            self.footer["hrefs"].append(a["href"])
        if "id" in a:
            self.ids.add(a["id"])
        for name in ("href", "src", "srcset", "poster", "data-src"):
            if a.get(name):
                self.refs.append((tag, name, a[name], a.get("rel") or ""))
        if tag == "img" and not (a.get("alt") or "").strip():
            self.problems.append(f"an <img> without alt text: {a.get('src')}")
        if tag == "a" and not a.get("href"):
            self.problems.append("an <a> without href")

    def handle_endtag(self, tag):
        if tag == "script":
            self._in_data = False
        if tag == "footer":
            self._in_footer -= 1

    def handle_data(self, data):
        if self._in_data:
            self.data[-1] += data
        if self._in_footer:
            self.footer["text"] += data


def external(value):
    return value.startswith(("http://", "https://", "//"))


def read(path):
    page = Page()
    page.feed(path.read_text(encoding="utf-8"))
    return page


def reference_problems(name, page, pages):
    """What is wrong with the links and the loaded files of one page."""
    problems = []
    for tag, attribute, value, rel in page.refs:
        if value.startswith(("data:", "mailto:")):
            continue
        if external(value):
            # A link to another site is fine. Loading from one is not.
            if loads(tag, attribute, rel):
                problems.append(f"{name}: <{tag} {attribute}> loads from another site: {value}")
            continue
        target, _, anchor = value.partition("#")
        file = (SITE / name).parent / target if target else SITE / name
        if not file.is_file():
            problems.append(f"{name}: <{tag} {attribute}> points at a missing file: {value}")
            continue
        key = file.resolve().relative_to(SITE).as_posix()
        if anchor and file.suffix == ".html" and anchor not in pages[key].ids:
            problems.append(f"{name}: no id '{anchor}' in {key} (from {value})")
    return problems


# The WebAssembly demos share their page with the nightly run's self-contained test page,
# which is no page of the site's own: they are not described to crawlers.
UNDESCRIBED = ("demo/",)


def nodes(value):
    """Every JSON object inside a JSON-LD value, at any depth."""
    if isinstance(value, dict):
        yield value
        for inner in value.values():
            yield from nodes(inner)
    elif isinstance(value, list):
        for inner in value:
            yield from nodes(inner)


def data_problems(texts) -> list[str]:
    """The JSON-LD parses and describes the project as site_meta.software() does."""
    if not texts:
        return ["no JSON-LD (<script type=\"application/ld+json\">)"]
    found = []
    for text in texts:
        try:
            found += list(nodes(json.loads(text)))
        except json.JSONDecodeError as error:
            return [f"the JSON-LD does not parse: {error}"]
    software = [n for n in found if n.get("@type") == "SoftwareSourceCode"]
    if not software:
        return ["the JSON-LD has no SoftwareSourceCode"]
    expected = site_meta.software()
    return [f"the JSON-LD's SoftwareSourceCode says {key} = {node.get(key)!r}, tools/site_meta.py says {value!r}"
            for node in software for key, value in expected.items() if node.get(key) != value]


def meta_problems(name, page) -> list[str]:
    """Canonical address, link-preview tags and a description that they repeat."""
    address = site_meta.url(name)
    problems = [] if page.canonical == address else [f"the canonical address is {page.canonical}, not {address}"]
    meta = page.meta
    if meta.get("og:url") != address:
        problems.append(f"og:url is {meta.get('og:url')}, not {address}")
    if meta.get("text-scale") != "scale":
        problems.append('no <meta name="text-scale" content="scale">: the page follows the text size of the system')
    for key in ("description", "og:title", "og:type", "twitter:card"):
        if not meta.get(key, "").strip():
            problems.append(f"no <meta> {key}")
    if meta.get("og:description") != meta.get("description"):
        problems.append("og:description differs from the description")
    image = meta.get("og:image", "")
    if not image.startswith(site_meta.SITE) or not (SITE / image[len(site_meta.SITE):]).is_file():
        problems.append(f"og:image is no picture of this site: {image!r}")
    return problems


def footer_problems(name, page) -> list[str]:
    problems = []
    if not any(h.split("/")[-1] == site_meta.AGENT_INDEX for h in page.footer["hrefs"]):
        problems.append(f"the footer does not link {site_meta.AGENT_INDEX}")
    if site_meta.DISCLAIMER not in " ".join(page.footer["text"].split()):
        problems.append(f"the footer does not say \"{site_meta.DISCLAIMER}\"")
    return problems


def description_problems(name, page) -> list[str]:
    """What one page tells crawlers and agents about itself."""
    if name.startswith(UNDESCRIBED):
        return []
    found = meta_problems(name, page) + data_problems(page.data) + footer_problems(name, page)
    return [f"{name}: {p}" for p in found]


def structure_problems(name, page) -> list[str]:
    """WCAG 1.3.1 and 2.1.1: one h1, no heading level skipped on the way down, every <nav> named,
    and a table that scrolls sideways can take the keyboard."""
    found = []
    if page.headings.count(1) != 1:
        found.append(f"{page.headings.count(1)} <h1>, a page has one")
    previous = 0
    for level in page.headings:
        if level > previous + 1:
            found.append(f"a heading <h{level}> follows <h{previous}>: no level is skipped")
            break
        previous = level
    if not all(page.navs):
        found.append("a <nav> without a non-blank aria-label")
    if not all(page.tables):
        found.append('a <div class="table"> without tabindex="0": a table that scrolls cannot be reached with the keyboard')
    return [f"{name}: {p}" for p in found]


def crawler_problems(names) -> list[str]:
    """robots.txt admits every crawler and names the sitemap; the sitemap lists every page."""
    problems = []
    robots = SITE / "robots.txt"
    text = robots.read_text(encoding="utf-8") if robots.is_file() else ""
    if not text:
        problems.append("robots.txt is missing: run python3 tools/docs.py build")
    elif "User-agent: *\nAllow: /\n" not in text or "Disallow: /\n" in text:
        problems.append("robots.txt does not admit every crawler to every page")
    elif f"Sitemap: {site_meta.SITE}sitemap.xml" not in text:
        problems.append("robots.txt does not name the sitemap")
    sitemap = SITE / "sitemap.xml"
    if not sitemap.is_file():
        return problems + ["sitemap.xml is missing: run python3 tools/docs.py build"]
    listed = {e.text for e in ElementTree.parse(sitemap).iter("{http://www.sitemaps.org/schemas/sitemap/0.9}loc")}
    for name in names:
        if not name.startswith(UNDESCRIBED) and site_meta.url(name) not in listed:
            problems.append(f"sitemap.xml does not list {name}")
    for address in sorted(listed):
        path = address[len(site_meta.SITE):] if address.startswith(site_meta.SITE) else None
        if path is None or not (SITE / (path or "index.html")).is_file():
            problems.append(f"sitemap.xml lists {address}, which is no page of the site")
    return problems


def agent_index_problems() -> list[str]:
    index = SITE / site_meta.AGENT_INDEX
    text = index.read_text(encoding="utf-8") if index.is_file() else ""
    if not text.startswith(f"# {site_meta.NAME}\n"):
        return [f"{site_meta.AGENT_INDEX} is missing or does not open with the name: run python3 tools/docs.py build"]
    return [] if "## When to choose it" in text else [f"{site_meta.AGENT_INDEX} does not say when to choose it"]


ROOT = SITE.parent
RELEASE = re.compile(r"<!-- release -->(.*?)<!-- /release -->", re.S)
RELEASE_PAGE = "index.html"


def released() -> tuple[str, str | None]:
    """The version of CMakeLists.txt, and the date of its heading in CHANGELOG.md (None if it has none)."""
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    version = re.search(r"^project\(\w+ VERSION (\d+\.\d+\.\d+)", cmake, re.M).group(1)
    changelog = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    heading = re.search(rf"^## {re.escape(version)} - (\d{{4}}-\d\d-\d\d)\b", changelog, re.M)
    return version, heading.group(1) if heading else None


def release_line(version: str, date: str) -> str:
    """What the overview shows between <!-- release --> and <!-- /release -->."""
    repository = site_meta.REPOSITORY
    return (f'Version {version}, released {date}. <a href="{repository}/blob/main/CHANGELOG.md">What changed</a> '
            f'&middot; <a href="{repository}/releases/tag/v{version}">The release</a>')


def release_problems(text: str, page) -> list[str]:
    """The release line and the JSON-LD's version are the version of CMakeLists.txt."""
    version, date = released()
    if date is None:
        return [f"CHANGELOG.md has no heading '## {version} - YYYY-MM-DD' for the version of CMakeLists.txt"]
    shown = RELEASE.findall(text)
    expected = release_line(version, date)
    problems = [] if shown == [expected] else [f"{RELEASE_PAGE}: the release line is not: {expected}"]
    versions = {n.get("version") for t in page.data for n in nodes(json.loads(t))
                if n.get("@type") == "SoftwareSourceCode"}
    if versions != {version}:
        problems.append(f"{RELEASE_PAGE}: the JSON-LD's version is {versions or 'missing'}, not {version}")
    return problems


FAQ_PAGE = "index.html"


class Questions(HTMLParser):
    """The questions and answers of the page: each <details class="faq">, its <summary> the question."""

    def __init__(self):
        super().__init__()
        self.found = []    # [question, answer]
        self._depth = 0    # inside a <details class="faq">
        self._summary = False

    def handle_starttag(self, tag, attrs):
        if tag == "details" and "faq" in (dict(attrs).get("class") or "").split():
            self._depth = 1
            self.found.append(["", ""])
        elif tag == "details" and self._depth:
            self._depth += 1
        self._summary = self._summary or (self._depth and tag == "summary")

    def handle_endtag(self, tag):
        if tag == "summary":
            self._summary = False
        if tag == "details" and self._depth:
            self._depth -= 1

    def handle_data(self, data):
        if self._depth:
            self.found[-1][0 if self._summary else 1] += data


def plain(text: str) -> str:
    return " ".join(text.split())


def faq_problems(text: str, page) -> list[str]:
    """The questions the page shows are, word for word, the JSON-LD's FAQPage, in the same order."""
    shown = Questions()
    shown.feed(text)
    visible = [(plain(q), plain(a)) for q, a in shown.found]
    marked = [(plain(n.get("name", "")), plain(n.get("acceptedAnswer", {}).get("text", "")))
              for t in page.data for faq in nodes(json.loads(t)) if faq.get("@type") == "FAQPage"
              for n in faq.get("mainEntity", [])]
    if not visible:
        return [f"{FAQ_PAGE}: no question (<details class=\"faq\">)"]
    if visible == marked:
        return []
    differ = next((v[0] for v, m in zip(visible, marked) if v != m), None)
    where = f"first at: {differ}" if differ else f"{len(visible)} shown, {len(marked)} in the JSON-LD"
    return [f"{FAQ_PAGE}: the questions differ from the JSON-LD's FAQPage, {where}"]


def main():
    # Every page, also the generated ones in subfolders, by its path inside the site.
    pages = {p.relative_to(SITE).as_posix(): read(p) for p in sorted(SITE.rglob("*.html"))}
    problems = []
    if not pages:
        problems.append("no pages found")

    for name, page in pages.items():
        problems += [f"{name}: {p}" for p in page.problems]
        problems += reference_problems(name, page, pages)
        problems += description_problems(name, page)
        if not name.startswith(UNDESCRIBED):
            problems += structure_problems(name, page)
        if "/" not in name:
            problems += docs.site_snippet_problems(name, (SITE / name).read_text(encoding="utf-8"))
    problems += crawler_problems(pages) + agent_index_problems()
    problems += release_problems((SITE / RELEASE_PAGE).read_text(encoding="utf-8"), pages[RELEASE_PAGE])
    problems += faq_problems((SITE / FAQ_PAGE).read_text(encoding="utf-8"), pages[FAQ_PAGE])

    problems += page_numbers.all_page_problems()

    problems += [f"style.css: {p}" for p in check_contrast.problems()]

    css = (SITE / "style.css").read_text(encoding="utf-8")
    if "@import" in css or "url(" in css:
        problems.append("style.css: loads another resource (@import or url())")

    for p in problems:
        print(p)
    print(f"{len(pages)} pages, {sum(len(p.refs) for p in pages.values())} references, "
          f"{len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
