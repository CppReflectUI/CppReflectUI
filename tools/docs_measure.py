#!/usr/bin/env python3
"""Measures the compile-time numbers that the pages of docs/ show, and writes them to tools/metrics/numbers.json.

    python3 tools/docs_measure.py build/host-v96 --runs 3 --write     measure everything, write the group `measured`
    python3 tools/docs_measure.py build/host-v96 core hdr_list        measure only these, print them

Each experiment is a small program that this tool writes next to the build directory and compiles with the command of
tests/all_header.cpp (the flags of the host-v96 build). The number of a page is the minimum of the runs, in billions
of instructions of cc1plus (tools/compile_report.py), the unit the pages state; the seconds and the peak memory come
from the same runs, and the size in flash is `size` of the object file made with -Os, less the object of an empty main.
`python3 tools/page_numbers.py write` writes the numbers into the pages: `measured.<id>.<field>`. Uses the standard library.
"""

import argparse
import copy
import datetime
import json
import os
import pathlib
import shlex
import statistics
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import compile_report as cr  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent
NUMBERS = ROOT / "tools" / "metrics" / "numbers.json"
TEMPLATE = "tests/all_header.cpp"
BILLION = 1e9
DEFAULT_RUNS = 3

CORE = "#include <crui/crui.hpp>\n"
EMPTY_MAIN = "int main() { return 0; }\n"

OPT_IN = ["list", "look", "font", "image", "runtime", "theme", "repeat", "encoded_image", "scaled_font", "pointer",
          "one_of", "shown", "gesture", "icons", "mode_look", "resolver"]
EIGHT_ICONS = ["arrow-left", "arrow-right", "check", "gear", "house", "plus", "minus", "x"]


def labels(n: int, extra: str = "", state: bool = False) -> str:
    """A mounted screen of n labels: the program of the research notes (docs/research/compile-diagnosis.md)."""
    parts = []
    for i in range(n):
        ident = f'.id = "l{i}", ' if extra == "id" else ""
        text = ".text = crui::bind(s, \"{}\")" if state else f'.text = "t{i}"'
        parts.append(f"crui::label({{{ident}{text}}})")
    state_decl = "constinit crui::state<crui::counter> s{crui::counter{0}};\n" if state else ""
    return (f"{CORE}{state_decl}constexpr auto ui = crui::column({{}}, {', '.join(parts)});\n"
            "constinit crui::frame<320, 240> frame;\n"
            "int main() { crui::application app; crui::display display{app, frame};\n"
            "  auto root = crui::mount<ui>(display.screen()); return root ? 0 : 1; }\n")


def font_program(ttf: str, size: int, chars: str | None = None, latin1: bool = False, plus: str | None = None) -> str:
    extra = ""
    if plus is not None:
        extra = f', crui::ascii_plus<"{plus}">'
    if chars is not None:
        extra = f', "{chars}"'
    if latin1:
        extra = ", crui::latin1"
    return (f"#include <crui/font.hpp>\n{CORE}using namespace crui::units;\n"
            f'constexpr unsigned char ttf[] = {{\n#embed "fonts/{ttf}"\n}};\n'
            f"constexpr const lv_font_t* f = crui::font<ttf>({size} * px{extra});\n"
            "const lv_font_t* keep() { return f; }\nint main() { return keep() ? 0 : 1; }\n")


def make_png(path: pathlib.Path, size: int, alpha: bool) -> None:
    """A picture of a smooth gradient, with or without see-through pixels: what the pages call 32 x 32 and 128 x 128."""
    import struct
    import zlib
    channels = 4 if alpha else 3
    rows = b"".join(b"\0" + bytes(v for x in range(size)
                                 for v in ((x * 255 // size, y * 255 // size, 128, (x + y) * 255 // (2 * size))
                                           if alpha else (x * 255 // size, y * 255 // size, 128)))
                    for y in range(size))

    def chunk(kind: bytes, data: bytes) -> bytes:
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

    header = struct.pack(">IIBBBBB", size, size, 8, 6 if alpha else 2, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
    assert channels


def image_program(name: str) -> str:
    return (f"#include <crui/image.hpp>\n{CORE}using namespace crui::units;\n"
            f'constexpr unsigned char png[] = {{\n#embed "{name}"\n}};\n'
            "constexpr auto img = crui::image_file<png>;\n"
            "const void* keep() { return &*img; }\nint main() { return keep() ? 0 : 1; }\n")


EXPERIMENTS: dict[str, str] = {
    "empty": EMPTY_MAIN,
    "core": CORE + EMPTY_MAIN,
    "all": "#include <crui/all.hpp>\n" + EMPTY_MAIN,
    "icons_table": f"#include <crui/icons.hpp>\n{CORE}constexpr auto g = crui::glyph<\"gear\">;\n{EMPTY_MAIN}",
    "icons_eight": ("#include <crui/icons.hpp>\n" + CORE + "constexpr auto g = crui::glyphs<"
                    + ", ".join(f'"{i}"' for i in EIGHT_ICONS) + ">;\n" + EMPTY_MAIN),
    "lamps": f"#include <crui/signal_lamps.hpp>\n{CORE}constexpr auto g = crui::signal::lamps.dark.green;\n{EMPTY_MAIN}",
    "signal": f"#include <crui/signal.hpp>\n{CORE}{EMPTY_MAIN}",
    "labels_1": labels(1),
    "labels_10": labels(10),
    "labels_100": labels(100),
    "labels_10_ids": labels(10, "id"),
    "labels_10_bound": labels(10, state=True),
    "kinds_10": (ROOT / "tools" / "probes" / "ten_kinds.cpp").read_text(),
    "font_16": font_program("Barlow-Medium.ttf", 16),
    "font_16_plus_one": font_program("Barlow-Medium.ttf", 16, plus="\u00b7"),
    "font_16_plus_two": font_program("Barlow-Medium.ttf", 16, plus="\u00b7\u20ac"),
    "font_16_latin1": font_program("Barlow-Medium.ttf", 16, latin1=True),
    "font_16_sixteen": font_program("Barlow-Medium.ttf", 16, chars="0123456789:.,-+°"),
    "font_14": font_program("Barlow-Medium.ttf", 14),
    "font_24": font_program("Barlow-Medium.ttf", 24),
    "font_48": font_program("Barlow-Medium.ttf", 48),
    "font_208": font_program("BarlowCondensed-SemiBold.ttf", 208),
    "image_32_alpha": "@image 32 alpha",
    "image_128_alpha": "@image 128 alpha",
    "image_128_opaque": "@image 128 opaque",
}
for name in OPT_IN:
    EXPERIMENTS[f"hdr_{name}"] = f"{CORE}#include <crui/{name}.hpp>\n{EMPTY_MAIN}"
# Files of the repository that the pages name: measured as they stand.
REAL_FILES = {
    "signal_type_test": "tests/signal_type.cpp",
    "signal_linked_test": "tests/signal_linked.cpp",
    "large_tree": "tests/large_tree.cpp",
    "quick_start": "examples/quick_start/main.cpp",
}
SIGNAL_FONTS = ["body", "caption", "label", "numeral_2xl", "numeral_l", "numeral_m", "numeral_xl", "title"]
REAL_FILES.update({f"lib_text_{n}": f"lib/signal_type/font_text_{n}.cpp" for n in SIGNAL_FONTS})
PRINTER = ["copy", "scan", "print_page", "usb_page", "home_page", "settings_page", "ink_page", "shell", "queue"]
REAL_FILES.update({f"printer_{n}": f"examples/ports/slint/printer/{n}.cpp" for n in PRINTER})

# Programs of the build that print what a page states about memory: (target, {key: regular expression}).
RUN_TIME = {
    "lists": ("lists", {"row_mounted_bytes": r"mounted (\d+), crui::each", "row_each_bytes": r"crui::each (\d+) bytes",
                        "view_of_20_bytes": r"list of 20, without rows: (\d+) bytes"}),
    "printer_cost": ("printer_cost", {
        "heap_empty": r"heap: empty (\d+)", "heap_home": r"home (\d+), print", "heap_print": r"print (\d+) bytes",
        "widgets_home": r"widgets: home (\d+)", "widgets_print": r"widgets: home \d+, print (\d+)",
        "job_added_made": r"a job is added\s+deleted\s+\d+,\s+made\s+(\d+)",
        "job_cancelled_deleted": r"a job is cancelled\s+deleted\s+(\d+)",
        "shown_peak_above_empty": r"with crui::shown: peak heap \d+ bytes, (\d+) above",
        "both_pages_above_empty": r"at once: peak heap \d+ bytes, (\d+) above"}),
}


def entry_for(build: pathlib.Path, source: pathlib.Path) -> dict:
    """The compile command of the template test, for another file."""
    entries = cr.load_entries(build)
    template = cr.select(entries, TEMPLATE)
    entry = copy.deepcopy(template)
    stem = pathlib.Path(template["file"]).stem
    entry["file"] = str(source)
    tokens = shlex.split(entry["command"])
    tokens = [str(source) if t == template["file"] else t.replace(stem, source.stem) for t in tokens]
    tokens += [f"--embed-dir={ROOT / 'site' / 'media'}", f"--embed-dir={ROOT / 'tests' / 'data'}"]
    entry["command"] = shlex.join(tokens)
    entry.pop("output", None)
    return entry


def flash_of(entry: dict) -> int | None:
    """Bytes of the object file made with -Os (macOS `size -m`, else `size`): its read-only and data sections."""
    tokens = shlex.split(entry["command"])
    tokens = [t for t in tokens if t not in ("-g",)]
    with tempfile.TemporaryDirectory() as tmp:
        out = pathlib.Path(tmp) / "x.o"
        cmd = [t for t in tokens if not t.startswith("-O")] + ["-Os", "-c", "-o", str(out)]
        if "-o" in tokens:
            i = tokens.index("-o")
            cmd = [t for j, t in enumerate(tokens) if j not in (i, i + 1) and not t.startswith("-O")] + ["-Os", "-c", "-o", str(out)]
        done = subprocess.run(cmd, cwd=entry["directory"], capture_output=True, text=True)
        if done.returncode:
            return None
        text = subprocess.run(["size", "-m", str(out)], capture_output=True, text=True).stdout
        total = [line for line in text.splitlines() if line.strip().startswith("total")]
        # `size -m` prints "total N" for each segment; the object has one: __TEXT, and __DATA when it has data.
        return sum(int(line.split()[-1]) for line in total) if total else None


def cpu_seconds(entry: dict) -> float:
    """User and system seconds of one run of cc1plus: far steadier than the wall clock on a busy machine."""
    _, command = cr.prepared(entry)
    child = subprocess.Popen(command, cwd=entry["directory"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    _, _, usage = os.wait4(child.pid, 0)
    return usage.ru_utime + usage.ru_stime


def measure_one(build: pathlib.Path, name: str, text: str | None, path: str | None, runs: int, flash: bool) -> dict:
    scratch = build / "docs_measure"
    scratch.mkdir(exist_ok=True)
    if text is not None and text.startswith("@image"):
        _, size, kind = text.split()
        picture = scratch / f"{name}.png"
        make_png(picture, int(size), kind == "alpha")
        text = image_program(str(picture))
    if text is not None:
        source = scratch / f"{name}.cpp"
        source.write_text(text)
    else:
        source = ROOT / path
    try:
        entry = cr.select(cr.load_entries(build), str(source)) if text is None else entry_for(build, source)
    except cr.ReportError:
        entry = entry_for(build, source)
    rows = []
    for _ in range(runs):
        row = cr.measure(entry, name)
        if row["status"]:
            return {"error": row.get("error") or "failed"}
        rows.append(row)
    best = min(rows, key=lambda r: r["instructions"])
    cpu = min(cpu_seconds(entry) for _ in range(runs))
    result = {"g": round(best["instructions"] / BILLION, 3), "cpu_s": round(cpu, 1),
              "wall_s": round(min(r["wall_s"] for r in rows), 1),
              "peak_gb": round(max(r["peak_rss_mb"] for r in rows) / 1024, 2),
              "spread_g": round((max(r["instructions"] for r in rows) - best["instructions"]) / BILLION, 2)}
    if flash:
        result["flash_bytes"] = flash_of(entry)
    return result


def run_programs(build: pathlib.Path) -> dict:
    """Build and run the programs of RUN_TIME and read the numbers they print."""
    import re
    found = {}
    for name, (target, patterns) in RUN_TIME.items():
        subprocess.run(["cmake", "--build", str(build), "--target", target], check=True, capture_output=True)
        out = subprocess.run([str(build / "tests" / target)], capture_output=True, text=True, cwd=build).stdout
        found[name] = {key: int(m.group(1)) for key, rx in patterns.items() if (m := re.search(rx, out))}
        print(name, found[name], flush=True)
    return found


def derived(m: dict) -> dict:
    """What the pages state: each is a difference of two measured programs."""
    def g(k):
        return m[k]["g"]  # a missing experiment raises: derived() runs only when every one it names was measured

    def per(a, b, n=1):
        return round((g(a) - g(b)) / n, 3)

    out = {
        "core_g": g("core"),
        "all_extra_g": per("all", "core"),
        "icons_table_g": per("icons_table", "core"),
        "icons_each_g": per("icons_eight", "icons_table", 7),
        "icons_eight_g": per("icons_eight", "core"),
        "lamps_g": per("lamps", "core"),
        "signal_g": per("signal", "core"),
        "kind_first_g": per("kinds_10", "labels_10", 9),
        "node_g": per("labels_100", "labels_10", 90),
        "ten_labels_g": g("labels_10"),
        "ten_ids_g": g("labels_10_ids"),
        "ten_bound_g": g("labels_10_bound"),
        "font_extra_char_g": per("font_16_plus_one", "font_16"),
        "font_two_extra_percent": round((g("font_16_plus_two") / g("font_16") - 1) * 100, 1),
        "font_latin1_extra_g": per("font_16_latin1", "font_16"),
        "font_16_g": g("font_16"),
    }
    out["font_draw_g"] = per("font_16", "hdr_font")
    out["font_per_char_g"] = per("font_16_plus_two", "font_16_plus_one")
    for size in (14, 24, 48, 208):
        out[f"font_{size}_marginal_g"] = per(f"font_{size}", "core")
    for name in ("image_32_alpha", "image_128_alpha", "image_128_opaque"):
        out[f"{name}_marginal_g"] = per(name, "core")
    libs = [m[f"lib_text_{n}"]["g"] for n in SIGNAL_FONTS if f"lib_text_{n}" in m]
    if len(libs) == len(SIGNAL_FONTS):
        out["lib_font_min_g"], out["lib_font_max_g"] = round(min(libs), 1), round(max(libs), 1)
    printer = [m[f"printer_{n}"] for n in PRINTER if f"printer_{n}" in m]
    if len(printer) == len(PRINTER):
        out["printer_sum_g"] = round(sum(r["g"] for r in printer), 1)
        out["printer_sum_cpu_s"] = round(sum(r["cpu_s"] for r in printer))
        out["printer_largest_gb"] = max(r["peak_gb"] for r in printer)
    for n in OPT_IN:
        if f"hdr_{n}" in m:
            out[f"hdr_{n}_g"] = per(f"hdr_{n}", "core")
    return out


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("build")
    parser.add_argument("ids", nargs="*")
    parser.add_argument("--runs", type=int, default=DEFAULT_RUNS)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--no-flash", action="store_true")
    parser.add_argument("--run-time", action="store_true", help="also build and run the programs of RUN_TIME")
    args = parser.parse_args(argv)
    build = pathlib.Path(args.build).resolve()
    chosen = {k: (v, None) for k, v in EXPERIMENTS.items()}
    chosen.update({k: (None, v) for k, v in REAL_FILES.items()})
    if args.ids:
        chosen = {k: v for k, v in chosen.items() if k in args.ids}
    measured = {}
    for name, (text, path) in chosen.items():
        flash = not args.no_flash and (name.startswith(("font_", "image_")) or name == "empty")
        measured[name] = measure_one(build, name, text, path, args.runs, flash)
        print(name, measured[name], flush=True)
    if args.write:
        numbers = json.loads(NUMBERS.read_text(encoding="utf-8"))
        head = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT, capture_output=True, text=True).stdout.strip()
        base_flash = measured.get("empty", {}).get("flash_bytes")
        for name, row in measured.items():
            if row.get("flash_bytes") is not None and base_flash is not None and name != "empty":
                row["flash_bytes"] -= base_flash
        group = dict(numbers.get("measured", {}))
        group.update({"date": datetime.date.today().isoformat(), "commit": head,
                      "how": "tools/docs_measure.py, host-v96, GCC 16 on macOS arm64, instructions of cc1plus, "
                             f"minimum of {args.runs} runs",
                      "runs": args.runs})
        group.update({k: v for k, v in measured.items() if "error" not in v})
        group.pop("derived", None)
        group["derived"] = derived(group) if all(k in group for k in ("core", "all")) else {}
        numbers["measured"] = group
        if not args.ids or args.run_time:
            numbers["measured_run"] = {"date": group["date"], "commit": head,
                                       "how": "the programs of tests/ (lists, printer_cost) run on host-v96 and read",
                                       **run_programs(build)}
        NUMBERS.write_text(json.dumps(numbers, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
