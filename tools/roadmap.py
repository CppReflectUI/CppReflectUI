#!/usr/bin/env python3
"""Writes the roadmap of site/status.html and of docs/contributing.md from docs/roadmap.json.

    python3 tools/roadmap.py           writes both
    python3 tools/roadmap.py --check   fails when either is not what the data says

Each item of the data has a milestone, a size and a link that opens an issue of the template
partnership.yml with the item filled in, so a company that wants it built can say so. Uses the
standard library only.
"""

import argparse
import html
import json
import pathlib
import sys
import urllib.parse

ROOT = pathlib.Path(__file__).resolve().parent.parent
DATA = ROOT / "docs" / "roadmap.json"
COVERAGE = ROOT / "docs" / "migration" / "coverage.json"
CONFIG = ROOT / "docs" / "docs.json"
PAGE = ROOT / "site" / "status.html"
DOC = ROOT / "docs" / "contributing.md"
START = "<!-- roadmap:start (written by tools/roadmap.py from docs/roadmap.json: do not edit) -->"
END = "<!-- roadmap:end -->"
PILL = {"planned": "plan", "in-development": "part", "experimental": "part", "partial": "part"}
FIELDS = ("id", "title", "milestone", "size", "state", "what", "unblocks")


def item_problems(item: dict, data: dict, gaps: set[str]) -> list[str]:
    """What is wrong with one item: a missing field, an unknown name, a link that leads nowhere."""
    name = item.get("id", "?")
    problems = [f"{name}: no {field}" for field in FIELDS if not item.get(field)]
    if item.get("milestone") not in {m["id"] for m in data["milestones"]}:
        problems.append(f"{name}: no milestone is called {item.get('milestone')}")
    if item.get("size") not in data["sizes"]:
        problems.append(f"{name}: the size {item.get('size')} is none of {', '.join(data['sizes'])}")
    if item.get("state") not in data["states"]:
        problems.append(f"{name}: the state {item.get('state')} is none of {', '.join(data['states'])}")
    if "gap" in item and item["gap"] not in gaps:
        problems.append(f"{name}: docs/migration/coverage.json has no gap {item['gap']}")
    if "source" in item and not (ROOT / item["source"]).exists():
        problems.append(f"{name}: {item['source']} does not exist")
    return problems


def problems(data: dict) -> list[str]:
    gaps = {g["id"] for g in json.loads(COVERAGE.read_text())["gaps"]}
    found = [p for item in data["items"] for p in item_problems(item, data, gaps)]
    ids = [item.get("id") for item in data["items"]]
    found += [f"{i}: the id is used twice" for i in sorted({i for i in ids if ids.count(i) > 1})]
    return found


def repository() -> str:
    return json.loads(CONFIG.read_text())["repository"]


def fund_link(item: dict) -> str:
    """An issue of the template partnership.yml with the item and its title filled in."""
    query = urllib.parse.urlencode({"template": "partnership.yml", "item": item["id"],
                                    "title": f"Fund or build: {item['title']}"})
    return f"{repository()}/issues/new?{query}"


def more_link(item: dict, site: str) -> str | None:
    """Where an item is described: its gap on the status page, or its file in the repository."""
    if "gap" in item:
        return f"{site}status.html#gap-{item['gap']}"
    if "source" in item:
        kind = "tree" if (ROOT / item["source"]).is_dir() else "blob"
        return f"{repository()}/{kind}/main/{item['source']}"
    return None


def items_of(data: dict, milestone: str) -> list[dict]:
    return [item for item in data["items"] if item["milestone"] == milestone]


def row(item: dict, data: dict) -> str:
    e = html.escape
    more = more_link(item, "")
    title = f'<a href="{e(more)}">{e(item["title"])}</a>' if more else e(item["title"])
    state = "" if item["state"] == "planned" else \
        f' <span class="pill {PILL[item["state"]]}">{e(data["states"][item["state"]])}</span>'
    return (f'          <tr id="roadmap-{e(item["id"])}"><th scope="row"><strong>{title}</strong>{state}'
            f'<br><small>{e(item["what"])}</small></th>'
            f'<td>{e("; ".join(item["unblocks"]))}</td>'
            f'<td class="num" title="{e(data["sizes"][item["size"]])}">{e(item["size"])}</td>'
            f'<td><a href="{e(fund_link(item))}">Fund or build this</a></td></tr>')


def section(data: dict) -> str:
    """The roadmap band of the status page."""
    sizes = ", ".join(f"{k} {v}" for k, v in data["sizes"].items())
    parts = [START, '<section class="band tint" id="roadmap">', '  <div class="wrap">', '    <div class="head">',
             '      <div class="no">Roadmap</div>', '      <div>', '        <h2>What comes next.</h2>',
             f'        <p>By milestone, with what each item unblocks and its size: {html.escape(sizes)}. '
             'A size is an estimate of the work, not a price. "Fund or build this" opens an issue with the item '
             f'filled in. Written from <code>docs/roadmap.json</code>, updated {data["updated"]}.</p>',
             '      </div>', '    </div>']
    for milestone in data["milestones"]:
        anchor = "roadmap-" + milestone["id"].replace(".", "-")
        parts += [f'    <h3 id="{anchor}">{html.escape(milestone["title"])}</h3>',
                  f'    <p class="note">{html.escape(milestone["what"])}</p>',
                  '    <div class="table" tabindex="0">', '      <table>',
                  '        <thead><tr><th scope="col">Item</th><th scope="col">What it unblocks</th><th scope="col">Size</th><th scope="col"><span class="sr">Fund or build</span></th></tr></thead>',
                  '        <tbody>']
        parts += [row(item, data) for item in items_of(data, milestone["id"])]
        parts += ['        </tbody>', '      </table>', '    </div>']
    parts += ['  </div>', '</section>', END]
    return "\n".join(parts)


def markdown(data: dict) -> str:
    """The list of docs/contributing.md: one line an item, with its size and its funding link."""
    site = json.loads(CONFIG.read_text())["site"]
    lines = [START, ""]
    for milestone in data["milestones"]:
        lines += [f"**{milestone['title']}.** {milestone['what']}", ""]
        for item in items_of(data, milestone["id"]):
            more = more_link(item, site)
            title = f"[{item['title']}]({more})" if more else item["title"]
            lines.append(f"- {title} ({item['size']}): {item['what']} [Fund or build this]({fund_link(item)}).")
        lines.append("")
    return "\n".join(lines + [END])


def replaced(text: str, block: str, where: str) -> str:
    start, end = text.find(START), text.find(END)
    if start < 0 or end < start:
        sys.exit(f"roadmap: {where} has no roadmap block: put the two comment lines where it goes")
    return text[:start] + block + text[end + len(END):]


def main(arguments: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Writes the roadmap of the status page and of the contributing page.")
    parser.add_argument("--check", action="store_true", help="fail when a page is not what the data says")
    options = parser.parse_args(arguments)
    data = json.loads(DATA.read_text())
    found = problems(data)
    for problem in found:
        print(f"roadmap: {problem}")
    if found:
        return 1
    targets = {PAGE: section(data), DOC: markdown(data)}
    stale = []
    for path, block in targets.items():
        text = path.read_text()
        wanted = replaced(text, block, path.relative_to(ROOT))
        if wanted != text:
            stale.append(path.relative_to(ROOT))
            if not options.check:
                path.write_text(wanted)
    if options.check and stale:
        print(f"roadmap: {', '.join(map(str, stale))} differ from docs/roadmap.json: run python3 tools/roadmap.py")
        return 1
    print(f"roadmap: {len(data['items'])} items, {'checked' if options.check else 'written'}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
