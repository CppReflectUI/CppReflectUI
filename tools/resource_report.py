#!/usr/bin/env python3
"""Where a firmware's memory goes: by app screen, by shared part and by library feature.

  . $IDF_PATH/export.sh && python tools/resource_report.py --map build/x/x.map \\
      --port ports/<port>/<project>/resources.json --out build/x/resources

The sizes are esp-idf-size's (--sizes takes its raw JSON instead of running it). The port file says
what is a region and its capacity, which object files make a screen or a shared part, and which
symbols or objects belong to a library feature; docs/resources.md describes it. The tool writes
resources.json and resources.md into --out. It fails instead of writing a report whose rows do not
add up to the linker's own totals, or whose parts of a row do not add up to the row.
"""
import argparse
import bisect
import collections
import dataclasses
import fnmatch
import importlib.metadata
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile

RAW_VERSION = "1.0"
LINKER_CAPACITY = "linker"
# A mergeable pool of strings: the linker keeps one and charges all of it to the first object.
MERGED_NAME = r"\.\S*\.str\d+\.\d+"
MERGED_ENTRY = re.compile(
    r"^ (?P<name>" + MERGED_NAME + r")\s+0x[0-9a-f]+\s+(?P<size>0x[0-9a-f]+) "
    r"(?P<archive>\S.*?)\((?P<object>[^()\n]+)\)\n\s+(?P<before>0x[0-9a-f]+) \(size before relaxing\)",
    re.MULTILINE)
OUTPUT_SECTION = re.compile(r"^(\.[\w.]+)", re.MULTILINE)
COMPILER = re.compile(r"/esp-(\d+\.\d+\.\d+_\d+)/")
MAP_START = "Linker script and memory map"
MERGED_ROW = "merged strings"
PADDING_ROW = "linker padding"
UNCLAIMED_ROW = "no pattern"
UNATTRIBUTED = "unattributed"
SCREEN, SHARED, PLATFORM = "screen", "shared", "platform"
KINDS = (SCREEN, SHARED, PLATFORM, UNATTRIBUTED)
PERCENT = 100
PERCENT_PLACES = 1
HEX = 16
JSON_INDENT = 2
TOOL_ROWS = (MERGED_ROW, PADDING_ROW)  # made by the tool from no one object, so they have no parts
OTHERS = "others"  # the one entry for the objects past the bound; an object's key has a ':'
MAX_OBJECTS = 12   # of a row, in resources.json: a screen has fewer, and LVGL's row has hundreds
MAX_SYMBOLS = 8    # of an object, in resources.json: what is worth a look in one object
SYMBOL_LIMIT = 256       # characters of a symbol in resources.json: a mangled name can have thousands
PAGE_ROWS = 5            # rows of a region whose parts resources.md lists, the largest
PAGE_SYMBOLS = 3         # symbols of an object in a cell of resources.md
PAGE_SYMBOL_LIMIT = 80   # characters of a symbol in resources.md, so that a cell stays readable
ELLIPSIS = "..."


class ReportError(Exception):
    pass


@dataclasses.dataclass
class Item:
    """What one object file put into one output section."""
    section: str
    archive: str
    object: str
    size: int
    symbols: dict

    @property
    def key(self):
        return f"{os.path.basename(self.archive)}:{self.object}"


@dataclasses.dataclass
class Sizes:
    sections: dict  # output section -> bytes
    memory: dict    # memory type -> {"size", "used", "sections"}
    items: list
    image_size: int
    target: str


def parse_sizes(raw):
    if raw.get("version") != RAW_VERSION:
        raise ReportError(f"esp-idf-size raw data of version {raw.get('version')!r}, not {RAW_VERSION!r}")
    sections, memory, items = {}, {}, []
    for type_name, kind in raw["memory_types"].items():
        memory[type_name] = {"size": kind["size"], "used": kind["used"], "sections": list(kind["sections"])}
        for name, section in kind["sections"].items():
            sections[name] = section["size"]
            items.extend(section_items(name, section))
    return Sizes(sections, memory, items, raw["image_size"], raw["target"])


def section_items(name, section):
    return [Item(name, archive, obj, data["size"],
                 {symbol: s["size"] for symbol, s in data["symbols"].items()})
            for archive, held in section["archives"].items()
            for obj, data in held["object_files"].items()]


def merged_excess(map_text):
    """{(section, archive, object, symbol): bytes of other objects' strings charged to it}."""
    text = map_text[max(map_text.find(MAP_START), 0):]
    heads = [(m.start(), m.group(1)) for m in OUTPUT_SECTION.finditer(text)]
    starts = [start for start, _ in heads]
    excess = collections.Counter()
    for m in MERGED_ENTRY.finditer(text):
        more = int(m["size"], HEX) - int(m["before"], HEX)
        at = bisect.bisect_right(starts, m.start()) - 1
        if more > 0 and at >= 0:
            excess[heads[at][1], m["archive"], m["object"], m["name"]] += more
    return excess


def take_merged(sizes, excess):
    """Takes the merged bytes out of the objects they were charged to; {section: bytes}."""
    by_place = {(i.section, i.archive, i.object): i for i in sizes.items}
    taken = collections.Counter()
    for (section, archive, obj, symbol), bytes_ in excess.items():
        item = by_place.get((section, archive, obj))
        if item is None or item.symbols.get(symbol, 0) < bytes_:
            raise ReportError(f"the map's merged strings of {obj} ({symbol}) are not in the size data")
        item.symbols[symbol] -= bytes_
        item.size -= bytes_
        taken[section] += bytes_
    return taken


def padding(sizes):
    """{section: bytes no object holds}. Call before take_merged changes the objects."""
    held = collections.Counter()
    for item in sizes.items:
        held[item.section] += item.size
    gaps = {name: size - held[name] for name, size in sizes.sections.items()}
    over = [name for name, gap in gaps.items() if gap < 0]
    if over:
        raise ReportError(f"the objects of {', '.join(over)} are larger than the section")
    return gaps


def matches(key, patterns):
    return any(fnmatch.fnmatchcase(key, pattern) for pattern in patterns)


def names_matching(key, groups):
    return [g["name"] for g in groups if matches(key, g.get("objects", []))]


def owner(item, port):
    """(kind, row name) of an object, or a ReportError message."""
    screens = names_matching(item.key, port["screens"])
    if len(screens) > 1:
        return f"{item.key} matches {len(screens)} screens: {', '.join(screens)}"
    if matches(item.key, port["project"]):
        return project_owner(item.key, screens, port)
    if screens:
        return SCREEN, screens[0]
    platform = names_matching(item.key, port["platform"])
    return (PLATFORM, platform[0]) if platform else (UNATTRIBUTED, UNCLAIMED_ROW)


def project_owner(key, screens, port):
    found = [(SCREEN, n) for n in screens] + [(SHARED, n) for n in names_matching(key, port["buckets"])]
    if len(found) == 1:
        return found[0]
    if not found:
        return f"{key} is the project's and matches no screen and no bucket"
    return f"{key} matches more than one row: {', '.join(name for _, name in found)}"


def attribute(sizes, port):
    """{(section, kind, row): bytes}, the partition of every section."""
    gaps = padding(sizes)
    merged = take_merged(sizes, port["excess"])
    rows = collections.Counter()
    errors = set()
    for item in sizes.items:
        found = owner(item, port)
        if isinstance(found, str):
            errors.add(found)
        else:
            rows[(item.section, *found)] += item.size
    if errors:
        raise ReportError("\n".join(sorted(errors)))
    for name, parts in ((PADDING_ROW, gaps), (MERGED_ROW, merged)):
        for section, bytes_ in parts.items():
            rows[(section, UNATTRIBUTED, name)] += bytes_
    return rows


def row_objects(sizes, port):
    """{(section, kind, row): objects}. Call after attribute, which refuses an object of no one row."""
    found = collections.defaultdict(list)
    for item in sizes.items:
        found[(item.section, *owner(item, port))].append(item)
    return found


def cut(name, limit):
    return name if len(name) <= limit else name[:limit - len(ELLIPSIS)] + ELLIPSIS


def largest(held):
    """(name, bytes) of what has bytes, the largest first, then by name."""
    return sorted(((n, b) for n, b in held.items() if b), key=lambda r: (-r[1], r[0]))


def object_part(key, bytes_, symbols):
    """The symbols are the size tool's: aliases share bytes, so they need not add up to the object."""
    return {"object": key, "bytes": bytes_,
            "symbols": [{"symbol": cut(n, SYMBOL_LIMIT), "bytes": b} for n, b in largest(symbols)[:MAX_SYMBOLS]]}


def row_parts(items):
    """The objects of one row in one region, at most MAX_OBJECTS and one entry for the rest."""
    sizes, symbols = collections.Counter(), collections.defaultdict(collections.Counter)
    for item in items:
        sizes[item.key] += item.size
        symbols[item.key].update(item.symbols)
    ordered = largest(sizes)
    parts = [object_part(key, bytes_, symbols[key]) for key, bytes_ in ordered[:MAX_OBJECTS]]
    rest = ordered[MAX_OBJECTS:]
    if rest:
        parts.append({"object": OTHERS, "bytes": sum(b for _, b in rest), "count": len(rest)})
    return parts


def check_parts(region_name, listed):
    """The parts of every row that is made of objects add up to the row."""
    for row in listed:
        total = sum(p["bytes"] for p in row["parts"])
        if row["name"] not in TOOL_ROWS and total != row["bytes"]:
            raise ReportError(f"{region_name}: the parts of {row['name']} add up to {total}, "
                              f"the row has {row['bytes']}")


def check_totals(sizes):
    """The linker's own sum of each memory type agrees with its sections."""
    for name, kind in sizes.memory.items():
        total = sum(sizes.sections[s] for s in kind["sections"])
        if total != kind["used"]:
            raise ReportError(f"the sections of {name} add up to {total}, the linker says {kind['used']}")


def check_listed(sizes, regions):
    """No section is outside every region: its bytes would be in no table."""
    listed = {s for region in regions for s in region["sections"]}
    outside = [s for s, size in sizes.sections.items() if size and s not in listed]
    if outside:
        raise ReportError(f"in no region of the port file: {', '.join(outside)}")


def capacity_of(region, sizes):
    if region["capacity"] != LINKER_CAPACITY:
        return region["capacity"]
    found = [k["size"] for k in sizes.memory.values() if set(region["sections"]) & set(k["sections"])]
    if len(found) != 1 or not found[0]:
        raise ReportError(f"{region['name']}: the linker map gives no one capacity for it")
    return found[0]


def percent(used, capacity):
    return round(PERCENT * used / capacity, PERCENT_PLACES)


def region_rows(region, rows):
    inside = collections.Counter()
    for (section, kind, name), bytes_ in rows.items():
        if section in region["sections"]:
            inside[(kind, name)] += bytes_
    ordered = sorted(inside.items(), key=lambda r: (KINDS.index(r[0][0]), -r[1], r[0][1]))
    return [{"name": name, "kind": kind, "bytes": bytes_} for (kind, name), bytes_ in ordered if bytes_]


def subtotals(listed):
    """{kind: bytes} of the kinds a region has; a treemap shows each as its own number."""
    held = collections.Counter()
    for row in listed:
        held[row["kind"]] += row["bytes"]
    return dict(held)


def with_parts(region, listed, objects):
    """Each row with its parts. A row of the tool's own has none."""
    inside = collections.defaultdict(list)
    for (section, kind, name), items in objects.items():
        if section in region["sections"]:
            inside[(kind, name)] += items
    return [row | {"parts": row_parts(inside.get((row["kind"], row["name"]), []))} for row in listed]


def region_report(region, sizes, rows, objects):
    used = sum(sizes.sections.get(s, 0) for s in region["sections"])
    listed = region_rows(region, rows)
    total = sum(r["bytes"] for r in listed)
    if total != used:
        raise ReportError(f"{region['name']}: the rows add up to {total}, the linker says {used}")
    if region.get("equals") == "image_size" and used != sizes.image_size:
        raise ReportError(f"{region['name']}: {used} is not the image size {sizes.image_size}")
    capacity = capacity_of(region, sizes)
    listed = with_parts(region, listed, objects)
    check_parts(region["name"], listed)
    return {"name": region["name"], "used": used, "capacity": capacity, "percent": percent(used, capacity),
            "source": region["source"], "subtotals": subtotals(listed), "rows": listed}


def feature_of(features, key, symbol):
    for at, feature in enumerate(features):
        if matches(key, feature.get("objects", [])):
            return at
        if symbol and any(re.search(p, symbol) for p in feature.get("symbols", [])):
            return at
    return None


def item_features(features, item):
    """(feature index, bytes) for each symbol, and for what no symbol covers."""
    for symbol, bytes_ in item.symbols.items():
        yield feature_of(features, item.key, symbol), bytes_
    yield feature_of(features, item.key, None), item.size - sum(item.symbols.values())


def feature_report(sizes, port):
    """An overlay on the same bytes as the rows of the regions, so it is in none of their sums."""
    totals = collections.Counter()
    for item in sizes.items:
        for at, bytes_ in item_features(port["features"], item):
            if at is not None:
                totals[at, item.section] += bytes_
    return [{"name": feature["name"], "approximate": True,
             "bytes": {r["name"]: sum(totals[at, s] for s in r["sections"]) for r in port["regions"]}}
            for at, feature in enumerate(port["features"])]


def build_report(sizes, port, map_text):
    check_totals(sizes)
    check_listed(sizes, port["regions"])
    rows = attribute(sizes, port | {"excess": merged_excess(map_text)})
    objects = row_objects(sizes, port)
    return {"regions": [region_report(r, sizes, rows, objects) for r in port["regions"]],
            "features": feature_report(sizes, port)}


def table(head, lines):
    cells = [head, ["---"] * len(head), *lines]
    return "".join("| " + " | ".join(str(c) for c in line) + " |\n" for line in cells)


def fence(body):
    return f"```mermaid\n{body}```\n"


def label(text):
    return '"' + text.replace('"', "'") + '"'


def capacity_chart(regions):
    names = ", ".join(label(r["name"]) for r in regions)
    values = ", ".join(str(r["percent"]) for r in regions)
    return fence(f'xychart-beta\n    title "Capacity used, percent"\n    x-axis [{names}]\n'
                 f'    y-axis "percent" 0 --> {PERCENT}\n    bar [{values}]\n')


def treemap(region):
    lines = ["treemap-beta", label(region["name"])]
    for kind in KINDS:
        held = [r for r in region["rows"] if r["kind"] == kind]
        if held:
            lines.append("    " + label(kind))
            lines += [f"        {label(r['name'])}: {r['bytes']}" for r in held]
    return fence("\n".join(lines) + "\n")


def region_section(region):
    lines = [[r["name"], r["kind"], r["bytes"]] for r in region["rows"]]
    kinds = [*region["subtotals"].items(), ("total", region["used"])]
    return (f"## {region['name']}\n\n" + table(["Kind", "Bytes"], kinds)
            + "\n" + table(["Row", "Kind", "Bytes"], lines) + "\n" + treemap(region))


def feature_section(report):
    names = [r["name"] for r in report["regions"]]
    lines = [[f["name"], *(f["bytes"][n] for n in names)] for f in report["features"]]
    return ("## Library features (approximate)\n\n"
            "The same bytes as above, seen by library feature. A feature is found by the names of "
            "symbols and object files, so a row is a guide and not a sum: do not add it to a screen.\n\n"
            + table(["Feature", *names], lines))


def code(name):
    """A symbol in a code span of a table cell: no control character, backtick or bare bar."""
    plain = "".join(c for c in name if c.isprintable() and c != "`")
    return "`" + cut(plain, PAGE_SYMBOL_LIMIT).replace("|", "\\|") + "`"


def part_line(row_name, part):
    if part["object"] == OTHERS:
        return [row_name, f"{OTHERS} ({part['count']} objects)", part["bytes"], ""]
    symbols = [f"{code(s['symbol'])} {s['bytes']}" for s in part["symbols"][:PAGE_SYMBOLS]]
    return [row_name, part["object"], part["bytes"], "<br>".join(symbols)]


def parts_details(region):
    held = sorted((r for r in region["rows"] if r["parts"]), key=lambda r: (-r["bytes"], r["name"]))
    lines = [part_line(r["name"], part) for r in held[:PAGE_ROWS] for part in r["parts"]]
    return (f"<details>\n<summary>{region['name']}</summary>\n\n"
            + table(["Row", "Object", "Bytes", "Largest symbols"], lines) + "\n</details>\n")


def parts_section(report):
    return "\n".join([
        "## Parts of the largest rows\n",
        f"The object files of the {PAGE_ROWS} largest rows of each region, and the largest symbols of each. "
        "Symbols may share bytes, so they need not add up to their object. resources.json has every row.\n",
        *[parts_details(r) for r in report["regions"] if any(row["parts"] for row in r["rows"])],
    ])


def markdown(report):
    tools = ", ".join(f"{name} {value}" for name, value in report["toolchain"].items() if value)
    capacity = [[r["name"], r["used"], r["capacity"], r["percent"], r["source"]] for r in report["regions"]]
    parts = [
        "# Resource report\n",
        f"Commit `{report['commit']}`. Toolchain: {tools}.\n",
        "Sizes are what the linker placed. What a program allocates while it runs is not here.\n",
        "## Capacity\n",
        table(["Region", "Used bytes", "Capacity bytes", "Percent", "Source of the capacity"], capacity),
        capacity_chart(report["regions"]),
        *[region_section(r) for r in report["regions"]],
        feature_section(report),
        parts_section(report),
    ]
    return "\n".join(parts)


def run_size_tool(map_path):
    """esp-idf-size's raw data of the map. It needs ESP-IDF's Python environment."""
    with tempfile.TemporaryDirectory() as scratch:
        out = pathlib.Path(scratch) / "sizes.json"
        subprocess.run([sys.executable, "-m", "esp_idf_size", "--format", "raw", "-o", str(out),
                        str(map_path)], check=True, stdout=subprocess.DEVNULL)
        return out.read_text()


def tool_version():
    try:
        return importlib.metadata.version("esp-idf-size")
    except importlib.metadata.PackageNotFoundError:
        return None


def toolchain(sizes, map_text):
    compiler = COMPILER.search(map_text)
    return {"target": sizes.target, "esp-idf": os.environ.get("ESP_IDF_VERSION"),
            "gcc": compiler[1] if compiler else None, "esp-idf-size": tool_version()}


def head_commit():
    return subprocess.run(["git", "rev-parse", "HEAD"], capture_output=True, text=True,
                          check=True).stdout.strip()


def parse_args(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--map", required=True, type=pathlib.Path, help="the linker map")
    parser.add_argument("--port", required=True, type=pathlib.Path, help="the port file")
    parser.add_argument("--out", required=True, type=pathlib.Path, help="the directory to write")
    parser.add_argument("--sizes", type=pathlib.Path, help="esp-idf-size raw JSON of the map")
    parser.add_argument("--commit", help="the commit built (default: HEAD)")
    return parser.parse_args(argv)


def write(out, report, port_path):
    target = out / "resources.json"
    if target.resolve() == port_path.resolve():
        raise ReportError("--out would overwrite the port file")
    out.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(report, indent=JSON_INDENT) + "\n")
    (out / "resources.md").write_text(markdown(report))


def run(args):
    map_text = args.map.read_text(errors="replace")
    raw = args.sizes.read_text() if args.sizes else run_size_tool(args.map)
    # Symbol names of esp-idf-size may hold raw control characters.
    sizes = parse_sizes(json.loads(raw, strict=False))
    port = json.loads(args.port.read_text())
    body = build_report(sizes, port, map_text)
    head = {"commit": args.commit or head_commit(), "toolchain": toolchain(sizes, map_text)}
    write(args.out, head | body, args.port)


def main(argv):
    try:
        run(parse_args(argv))
    except ReportError as error:
        print(f"resource_report: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
