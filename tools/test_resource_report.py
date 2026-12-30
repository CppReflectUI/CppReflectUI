#!/usr/bin/env python3
"""Tests of tools/resource_report.py on a small invented firmware."""
import contextlib
import io
import json
import pathlib
import re
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import resource_report as report  # noqa: E402

PORT = pathlib.Path(__file__).parent.parent / "ports/esp32s3_amoled_175/watch"
APP = "build/main/libapp.a"
LIB = "/home/someone/sdk/libgfx.a"
POOL = ".rodata.boot.str1.4"
PAGES = "_ZN4crui6detail10page_mountE"
# Of the pool's 50 bytes 20 are io.c.obj's own.
MAP = f"""Discarded input sections
 .rodata.gone.str1.4
                0x0        0x90 {LIB}(io.c.obj)
                 0x1 (size before relaxing)
Linker script and memory map
.flash.text     0x42000000      0x100
.flash.rodata   0x3c000000       0x80
 {POOL}
                0x3c000000       0x32 {LIB}(io.c.obj)
                                 0x14 (size before relaxing)
 .rodata.k.str1.1
                0x3c000032       0x00 {APP}(home.cpp.obj)
                                  0x8 (size before relaxing)
.dram0.bss      0x3fc00000       0x40
                0x40000000 /tools/esp-16.2.0_20260101/lib
"""


def held(**objects):
    return {"object_files": {name.replace("_", "."): {
        "size": size, "symbols": {symbol: {"size": bytes_} for symbol, bytes_ in symbols.items()}}
        for name, (size, symbols) in objects.items()}}


def raw():
    code = {APP: held(home_cpp_obj=(100, {f".text.{PAGES}": 60, ".text.home": 40}),
                      about_cpp_obj=(30, {".text.about": 30}), font_cpp_obj=(20, {".rodata.glyphs": 20})),
            LIB: held(draw_c_obj=(90, {".text.draw": 88}))}
    data = {LIB: held(io_c_obj=(50, {POOL: 50}))}
    bss = {APP: held(home_cpp_obj=(64, {".bss.rooms": 64}))}
    return {"version": "1.0", "target": "chip", "image_size": 384, "memory_types": {
        "Flash": {"size": 0, "used": 384, "sections": {
            ".flash.text": {"size": 256, "archives": code},
            ".flash.rodata": {"size": 128, "archives": data}}},
        "RAM": {"size": 640, "used": 64, "sections": {".dram0.bss": {"size": 64, "archives": bss}}}}}


def port():
    return {
        "project": ["libapp.a:*"],
        "regions": [{"name": "Flash", "sections": [".flash.text", ".flash.rodata"], "capacity": 1000,
                     "equals": "image_size", "source": "invented"},
                    {"name": "RAM", "sections": [".dram0.bss"], "capacity": "linker", "source": "map"}],
        "screens": [{"name": "home", "objects": ["libapp.a:home.cpp.obj"]},
                    {"name": "about", "objects": ["libapp.a:about.cpp.obj"]}],
        "buckets": [{"name": "fonts", "objects": ["libapp.a:font.cpp.obj"]}],
        "platform": [{"name": "graphics", "objects": ["libgfx.a:draw*"]}],
        "features": [{"name": "pages", "symbols": [r"N4crui6detail\d+page_"]},
                     {"name": "drawing", "objects": ["libgfx.a:draw*"]}]}


def build(sizes=None, ports=None, map_text=MAP):
    return report.build_report(report.parse_sizes(sizes or raw()), ports or port(), map_text)


def rows(body, region):
    listed = next(r for r in body["regions"] if r["name"] == region)["rows"]
    return {(r["kind"], r["name"]): r["bytes"] for r in listed}


class Partition(unittest.TestCase):
    def test_rows_add_up_to_each_section(self):
        self.assertEqual(rows(build(), "Flash"), {
            ("screen", "home"): 100, ("screen", "about"): 30, ("shared", "fonts"): 20,
            ("platform", "graphics"): 90, ("unattributed", "no pattern"): 20,
            ("unattributed", "merged strings"): 30, ("unattributed", "linker padding"): 94})
        self.assertEqual(rows(build(), "RAM"), {("screen", "home"): 64})

    def test_capacity_comes_from_the_port_file_or_the_linker(self):
        flash, ram = build()["regions"]
        self.assertEqual((flash["capacity"], flash["percent"]), (1000, 38.4))
        self.assertEqual((ram["capacity"], ram["percent"]), (640, 10.0))

    def test_a_section_may_be_in_two_regions(self):
        ports = port()
        ports["regions"].append({"name": "Again", "sections": [".dram0.bss"], "capacity": 64, "source": "x"})
        self.assertEqual(rows(build(ports=ports), "Again"), rows(build(), "RAM"))

    def test_only_a_pool_of_strings_that_grew_is_merged(self):
        self.assertEqual(dict(report.merged_excess(MAP)), {(".flash.rodata", LIB, "io.c.obj", POOL): 30})
        self.assertEqual(report.merged_excess(MAP.replace(".str1.4", ".strtod")), {})


def parts(body, region, name):
    listed = next(r for r in body["regions"] if r["name"] == region)["rows"]
    return next(r["parts"] for r in listed if r["name"] == name)


def with_fonts(count):
    """The invented firmware with `count` objects of fonts, the n-th of n bytes."""
    sizes = raw()
    code = sizes["memory_types"]["Flash"]["sections"][".flash.text"]
    code["archives"][APP]["object_files"].update(
        held(**{f"font_{n:03}_obj": (n, {}) for n in range(1, count + 1)})["object_files"])
    del code["archives"][APP]["object_files"]["font.cpp.obj"]
    total = sum(range(1, count + 1))
    code["size"] += total
    sizes["memory_types"]["Flash"]["used"] += total
    sizes["image_size"] += total
    ports = port()
    ports["buckets"] = [{"name": "fonts", "objects": ["libapp.a:font.*"]}]
    return sizes, ports


class Parts(unittest.TestCase):
    def test_parts_add_up_to_their_row_in_every_region(self):
        for region in build()["regions"]:
            for row in region["rows"]:
                if row["name"] not in report.TOOL_ROWS:
                    self.assertEqual(sum(p["bytes"] for p in row["parts"]), row["bytes"], row["name"])

    def test_a_row_of_one_object_with_its_symbols_largest_first(self):
        self.assertEqual(parts(build(), "Flash", "home"), [
            {"object": "libapp.a:home.cpp.obj", "bytes": 100,
             "symbols": [{"symbol": f".text.{PAGES}", "bytes": 60}, {"symbol": ".text.home", "bytes": 40}]}])

    def test_a_pool_of_strings_keeps_only_its_own_bytes(self):
        part, = parts(build(), "Flash", "no pattern")
        self.assertEqual((part["object"], part["bytes"], part["symbols"]),
                         ("libgfx.a:io.c.obj", 20, [{"symbol": POOL, "bytes": 20}]))

    def test_a_row_of_the_tool_has_no_parts(self):
        for name in report.TOOL_ROWS:
            self.assertEqual(parts(build(), "Flash", name), [])

    def test_an_object_in_two_sections_of_a_region_is_one_part(self):
        sizes = raw()
        sizes["memory_types"]["Flash"]["sections"][".flash.rodata"]["archives"][APP] = held(
            home_cpp_obj=(4, {".rodata.home": 4}))
        part, = parts(build(sizes), "Flash", "home")
        self.assertEqual(part["bytes"], 104)
        self.assertEqual([s["bytes"] for s in part["symbols"]], [60, 40, 4])

    def test_objects_past_the_bound_are_one_entry_after_the_largest(self):
        count = report.MAX_OBJECTS + 2
        sizes, ports = with_fonts(count)
        found = parts(build(sizes, ports), "Flash", "fonts")
        self.assertEqual([p["bytes"] for p in found[:-1]], list(range(count, 2, -1)))
        self.assertEqual(found[-1], {"object": "others", "bytes": 1 + 2, "count": 2})

    def test_no_entry_for_the_rest_at_the_bound(self):
        sizes, ports = with_fonts(report.MAX_OBJECTS)
        found = parts(build(sizes, ports), "Flash", "fonts")
        self.assertEqual(len(found), report.MAX_OBJECTS)
        self.assertNotIn("others", [p["object"] for p in found])

    def test_objects_of_one_size_are_in_order_of_their_names(self):
        items = [report.Item("s", APP, name, 5, {}) for name in ("b.obj", "a.obj")]
        self.assertEqual([p["object"] for p in report.row_parts(items)], ["libapp.a:a.obj", "libapp.a:b.obj"])

    def test_the_symbols_of_an_object_are_bounded_in_number_and_length(self):
        symbols = {f"{n:02}" + "x" * report.SYMBOL_LIMIT: n for n in range(1, report.MAX_SYMBOLS + 3)}
        part, = report.row_parts([report.Item("s", APP, "a.obj", 1000, symbols)])
        self.assertEqual([s["bytes"] for s in part["symbols"]],
                         list(range(report.MAX_SYMBOLS + 2, 2, -1)))
        self.assertEqual({len(s["symbol"]) for s in part["symbols"]}, {report.SYMBOL_LIMIT})

    def test_parts_that_do_not_add_up_are_refused(self):
        row = {"name": "home", "bytes": 100, "parts": [{"object": "a", "bytes": 99}]}
        with self.assertRaisesRegex(report.ReportError, "parts of home add up to 99, the row has 100"):
            report.check_parts("Flash", [row])

    def test_the_page_lists_the_parts_and_keeps_a_symbol_inside_its_cell(self):
        self.assertEqual(report.code("a|b`\x01c"), "`a\\|bc`")
        page = report.parts_section(build())
        self.assertIn("<details>\n<summary>Flash</summary>\n\n| Row | Object | Bytes | Largest symbols |", page)
        self.assertIn(f"| home | libapp.a:home.cpp.obj | 100 | `.text.{PAGES}` 60<br>`.text.home` 40 |", page)
        sizes, ports = with_fonts(report.MAX_OBJECTS + 2)
        self.assertIn("| fonts | others (2 objects) | 3 |  |", report.parts_section(build(sizes, ports)))

    def test_the_page_leaves_out_a_region_with_no_parts(self):
        body = build()
        for row in body["regions"][1]["rows"]:
            row["parts"] = []
        page = report.parts_section(body)
        self.assertIn("<summary>Flash</summary>", page)
        self.assertNotIn("<summary>RAM</summary>", page)


class Features(unittest.TestCase):
    def test_found_by_symbol_and_by_object_and_outside_the_sums(self):
        pages, drawing = build()["features"]
        self.assertEqual(pages, {"name": "pages", "approximate": True, "bytes": {"Flash": 60, "RAM": 0}})
        # The two bytes of the object that no symbol covers go with the object.
        self.assertEqual(drawing["bytes"], {"Flash": 90, "RAM": 0})


class Refusals(unittest.TestCase):
    def refused(self, message, **changed):
        with self.assertRaisesRegex(report.ReportError, message):
            build(**changed)

    def test_an_object_of_two_screens(self):
        ports = port()
        ports["screens"][1]["objects"].append("libapp.a:home*")
        self.refused("home.cpp.obj matches 2 screens: home, about", ports=ports)

    def test_an_object_of_two_screens_outside_the_project(self):
        ports = port()
        for screen in ports["screens"]:
            screen["objects"].append("libgfx.a:draw*")
        self.refused("draw.c.obj matches 2 screens", ports=ports)

    def test_a_project_object_of_no_row(self):
        ports = port()
        ports["buckets"] = []
        ports["platform"].append({"name": "rest", "objects": ["*"]})
        self.refused("font.cpp.obj is the project's and matches no screen", ports=ports)

    def test_a_project_object_of_a_screen_and_a_bucket(self):
        ports = port()
        ports["buckets"][0]["objects"].append("libapp.a:about*")
        self.refused("about.cpp.obj matches more than one row: about, fonts", ports=ports)

    def test_a_total_the_linker_does_not_have(self):
        sizes = raw()
        sizes["memory_types"]["Flash"]["used"] += 1
        self.refused("add up to 384, the linker says 385", sizes=sizes)

    def test_another_image_size(self):
        sizes = raw()
        sizes["image_size"] += 1
        self.refused("is not the image size", sizes=sizes)

    def test_objects_larger_than_their_section(self):
        sizes = raw()
        sizes["memory_types"]["RAM"]["sections"][".dram0.bss"]["size"] = 1
        sizes["memory_types"]["RAM"]["used"] = 1
        self.refused("larger than the section", sizes=sizes)

    def test_a_section_of_no_region(self):
        ports = port()
        ports["regions"].pop()
        self.refused("in no region of the port file: .dram0.bss", ports=ports)

    def test_merged_strings_the_sizes_do_not_hold(self):
        self.refused("are not in the size data", map_text=MAP.replace("(io.c.obj)", "(other.c.obj)"))

    def test_no_capacity_in_the_map(self):
        ports = port()
        ports["regions"][0]["capacity"] = "linker"
        self.refused("no one capacity", ports=ports)

    def test_another_version_of_the_size_data(self):
        self.refused("version '2.0'", sizes=raw() | {"version": "2.0"})


class Files(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory()
        self.addCleanup(self.scratch.cleanup)
        self.dir = pathlib.Path(self.scratch.name)
        (self.dir / "x.map").write_text(MAP)
        (self.dir / "sizes.json").write_text(json.dumps(raw()))
        (self.dir / "resources.json").write_text(json.dumps(port()))

    def run_tool(self, out):
        errors = io.StringIO()
        with contextlib.redirect_stderr(errors):
            status = report.main(["--map", str(self.dir / "x.map"), "--sizes", str(self.dir / "sizes.json"),
                                  "--port", str(self.dir / "resources.json"), "--out", str(out),
                                  "--commit", "abc123"])
        return status, errors.getvalue()

    def test_writes_both_files_without_a_path_of_the_machine(self):
        self.assertEqual(self.run_tool(self.dir / "out"), (0, ""))
        data = (self.dir / "out" / "resources.json").read_text()
        page = (self.dir / "out" / "resources.md").read_text()
        self.assertEqual(json.loads(data)["commit"], "abc123")
        self.assertEqual(json.loads(data)["toolchain"]["gcc"], "16.2.0_20260101")
        for text in (data, page):
            self.assertNotIn("/home/someone", text)

    def test_every_number_of_a_diagram_is_in_a_table(self):
        self.run_tool(self.dir / "out")
        page = (self.dir / "out" / "resources.md").read_text()
        self.assertIn('xychart-beta\n    title "Capacity used, percent"\n    x-axis ["Flash", "RAM"]', page)
        self.assertIn("bar [38.4, 10.0]", page)
        self.assertIn("| Flash | 384 | 1000 | 38.4 | invented |", page)
        self.assertIn('treemap-beta\n"Flash"\n    "screen"\n        "home": 100\n', page)
        self.assertIn("| home | screen | 100 |", page)
        # The numbers mermaid adds up itself: one for each kind, and the whole.
        self.assertIn("| screen | 130 |\n| shared | 20 |\n| platform | 90 |\n| unattributed | 144 |\n"
                      "| total | 384 |", page)

    def test_does_not_overwrite_the_port_file(self):
        status, errors = self.run_tool(self.dir)
        self.assertEqual(status, 1)
        self.assertIn("overwrite the port file", errors)


class Page(unittest.TestCase):
    def test_the_page_states_the_bounds_of_the_tool(self):
        page = (pathlib.Path(__file__).parent.parent / "docs/resources.md").read_text()
        for stated in (f"at most {report.MAX_OBJECTS} objects", f"at most {report.MAX_SYMBOLS} of its largest",
                       f"cut at {report.SYMBOL_LIMIT} characters", f"of the {report.PAGE_ROWS} largest rows",
                       f"with {report.PAGE_SYMBOLS} symbols"):
            self.assertIn(stated, page)


def watch_sources():
    """The sources of the watch's main component, as its CMakeLists.txt names them."""
    main = PORT / "main"
    text = (main / "CMakeLists.txt").read_text()
    named = re.search(r"SRCS (.*?) \$\{pages\}", text)[1].split()
    watch = main / re.search(r"set\(watch \$\{CMAKE_CURRENT_LIST_DIR\}/(\S+)\)", text)[1]
    patterns = re.findall(r"\$\{watch\}/(\S+?\.cpp)", text)
    return [main / name for name in named] + [path for p in patterns for path in watch.glob(p)]


class Watch(unittest.TestCase):
    def test_every_source_of_the_watch_has_one_row(self):
        # The nightly report of the built firmware fails for such an object; this needs no build.
        ports = json.loads((PORT / "resources.json").read_text())
        keys = {f"libmain.a:{source.name}.obj" for source in watch_sources()}
        self.assertIn("libmain.a:face.cpp.obj", keys)
        found = [report.owner(report.Item("", "libmain.a", key.partition(":")[2], 0, {}), ports)
                 for key in sorted(keys)]
        self.assertEqual([error for error in found if isinstance(error, str)], [])

if __name__ == "__main__":
    unittest.main()
