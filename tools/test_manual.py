#!/usr/bin/env python3
"""Tests of tools/manual.py on the manual of a small invented shop."""
import contextlib
import io
import json
import pathlib
import shutil
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import manual as tool  # noqa: E402
import manual_sheet as sheet  # noqa: E402
import scenario_report as report  # noqa: E402

SHOP = {
    "format": "cppreflectui.features", "version": 1,
    "features": [
        {"id": "basket", "title": "The basket", "tells": "The basket holds what the buyer chose.", "cases": []},
        {"id": "till", "title": "The till", "tells": "The buyer pays at the till.", "cases": []},
        {"id": "lamp", "title": "The lamp", "tells": "A lamp over the door.", "no_chapter": "nobody uses it",
         "cases": []}],
    "scenarios": [
        {"name": "sale", "title": "A sale", "verifies": ["basket.add"], "board": True},
        {"name": "paid", "title": "A sale is paid", "verifies": ["till.pays", "basket.add"], "board": True},
        {"name": "lit", "title": "The lamp is lit", "verifies": ["lamp.lit"], "board": True}],
}

PAGE = """# The shop

Welcome.

## The basket

<!-- feature: basket -->
<!-- /feature -->

Put things in.

<!-- steps: sale -->
<!-- /steps -->

## The till

<!-- feature: till -->
<!-- /feature -->

<!-- steps: paid 2-2 -->
<!-- /steps -->
"""


def screen(name, number, kept=True):
    entry = {"kind": "screen", "number": number, "why": "step"}
    return entry | ({"file": f"{name}-{number}.png", "sha256": "0"} if kept else {})


def step(name, says, number=0, kept=True):
    seen = [{"kind": "expected", "says": "It holds", "held": True}]
    return {"says": says, "seen": seen + ([screen(name, number, kept)] if number else [])}


def a_run(sale="passed", kept=True):
    return {"format": "cppreflectui.run", "version": 1, "commit": "abc", "changed_files": False, "place": "desk",
            "started": "2026-01-02T00:00:00Z",
            "scenarios": [
                {"name": "sale", "title": "A sale", "way": "", "verdict": sale, "held": 5, "failed": 0, "steps": [
                    step("sale", "Open the shop", 1, kept), step("sale", "Tap an apple | a pear", 2, kept),
                    step("sale", "Wait"), step("sale", "Tap [more]", 3, kept), step("sale", "Look at the basket", 4)]},
                {"name": "paid", "title": "A sale is paid", "way": "", "verdict": "passed", "held": 2, "failed": 0,
                 "steps": [step("paid", "Open the shop", 1), step("paid", "Tap PAY", 2)]}]}


def a_png(shade, level=9):
    """A picture of one row of 8 pixels of one shade, compressed at `level`."""
    rows = b"\x00" + bytes([shade]) * (4 * 8)
    header = struct.pack(">IIBBBBB", 8, 1, 8, 6, 0, 0, 0)
    return report.PNG_SIGNATURE + b"".join(
        report.png_chunk(kind, data)
        for kind, data in ((b"IHDR", header), (b"IDAT", zlib.compress(rows, level)), (b"IEND", b"")))


class Tool(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.dir = pathlib.Path(self.folder.name)
        self.page = self.dir / "manual" / "manual.md"
        self.page.parent.mkdir()
        self.page.write_text(PAGE, encoding="utf-8")
        self.shots = self.dir / "screenshots"
        self.shots.mkdir()
        for shade, file in enumerate(("sale-1.png", "sale-2.png", "sale-3.png", "sale-4.png", "paid-1.png",
                                      "paid-2.png")):
            (self.shots / file).write_bytes(a_png(shade, 0))
        self.write("features.json", SHOP)
        self.write("run.json", a_run())

    def write(self, name, document):
        (self.dir / name).write_text(json.dumps(document), encoding="utf-8")

    def tool(self, command, *more, run=True):
        given = [command, str(self.page), "--features", str(self.dir / "features.json"), *more]
        given += ["--run", str(self.dir / "run.json"), "--screenshots", str(self.shots)] if run else []
        said = io.StringIO()
        with contextlib.redirect_stderr(said), contextlib.redirect_stdout(io.StringIO()):
            try:
                status = tool.main(given)
            except SystemExit as stopped:
                status = stopped.code
        return status, said.getvalue()

    def lines(self):
        return self.page.read_text(encoding="utf-8").splitlines()

    def test_sync_writes_what_the_features_tell_and_the_steps_with_their_screens(self):
        self.assertEqual(self.tool("sync"), (0, ""))
        lines = self.lines()
        at = lines.index("<!-- feature: basket -->")
        self.assertEqual(lines[at + 1:at + 3], ["The basket holds what the buyer chose.", "<!-- /feature -->"])
        at = lines.index("<!-- steps: sale -->")
        self.assertEqual(lines[at + 1:at + 9], [
            "| 1. Open the shop | 2. Tap an apple \\| a pear | 3. Wait | 4. Tap \\[more\\] |",
            "|:-:|:-:|:-:|:-:|",
            '| <img src="pictures/sale-1.png" width="176" alt="The screen after step 1: Open the shop"> | <img '
            'src="pictures/sale-2.png" width="176" alt="The screen after step 2: Tap an apple &#124; a pear"> | '
            '*the screen as before* | <img src="pictures/sale-3.png" width="176" alt="The screen after step 4: Tap '
            '[more]"> |',
            "",
            "| 5. Look at the basket |",
            "|:-:|",
            '| <img src="pictures/sale-4.png" width="176" alt="The screen after step 5: Look at the basket"> |',
            "<!-- /steps -->"])

    def test_a_range_shows_those_steps_counted_from_one(self):
        self.tool("sync")
        lines = self.lines()
        at = lines.index("<!-- steps: paid 2-2 -->")
        self.assertEqual(lines[at + 1:at + 5], ["| 1. Tap PAY |", "|:-:|",
                                                '| <img src="pictures/paid-2.png" width="176" alt="The screen '
                                                'after step 1: Tap PAY"> |',
                                                "<!-- /steps -->"])

    def test_the_writers_lines_stay_and_a_second_sync_changes_nothing(self):
        self.tool("sync")
        once = self.page.read_bytes()
        self.assertIn(b"\nWelcome.\n", once)
        self.assertIn(b"\nPut things in.\n", once)
        self.tool("sync")
        self.assertEqual(self.page.read_bytes(), once)

    def test_the_pictures_shown_go_beside_the_page_in_fewer_bytes_and_show_the_same(self):
        self.tool("sync")
        kept = self.page.parent / "pictures"
        self.assertEqual(sorted(path.name for path in kept.iterdir()),
                         ["paid-2.png", "sale-1.png", "sale-2.png", "sale-3.png", "sale-4.png"])  # no paid-1
        ours, theirs = (kept / "sale-2.png").read_bytes(), (self.shots / "sale-2.png").read_bytes()
        self.assertLess(len(ours), len(theirs))
        self.assertTrue(tool.same_picture(ours, theirs))
        self.assertFalse(tool.same_picture(ours, (self.shots / "sale-3.png").read_bytes()))
        self.assertFalse(tool.same_picture(ours, b"no picture"))

    def test_a_picture_that_shows_the_same_is_not_written_again(self):
        self.tool("sync")
        ours = self.page.parent / "pictures" / "sale-1.png"
        ours.write_bytes(a_png(0, 1))  # as another zlib would have packed it
        before = ours.read_bytes()
        self.tool("sync")
        self.assertEqual(ours.read_bytes(), before)

    def test_a_picture_no_block_shows_any_more_is_removed_and_another_file_stays(self):
        self.tool("sync")
        kept = self.page.parent / "pictures"
        (kept / "old-7.png").write_bytes(a_png(9))
        (kept / "logo.png").write_bytes(a_png(9))
        status, said = self.tool("check")
        self.assertEqual(status, 1)
        self.assertIn("pictures/old-7.png is shown by no block", said)
        self.assertNotIn("logo.png", said)
        self.tool("sync")
        self.assertFalse((kept / "old-7.png").exists())
        self.assertTrue((kept / "logo.png").exists())

    def test_check_passes_a_synced_page_with_and_without_a_run(self):
        self.tool("sync")
        self.assertEqual(self.tool("check"), (0, ""))
        self.assertEqual(self.tool("check", run=False), (0, ""))

    def test_check_names_a_block_that_is_not_what_the_run_did(self):
        status, said = self.tool("check")  # never synced
        self.assertEqual(status, 1)
        self.assertIn("line 7: the block of basket is not what `manual.py sync` writes", said)
        self.assertIn("line 12: the block of sale is not what `manual.py sync` writes", said)
        self.assertIn("pictures/sale-1.png is not the picture of the run", said)
        self.tool("sync")
        self.write("run.json", a_run() | {"scenarios": [a_run()["scenarios"][0] | {"steps": a_run()["scenarios"][0][
            "steps"][:4] + [step("sale", "Look into the basket", 4)]}, a_run()["scenarios"][1]]})
        status, said = self.tool("check")
        self.assertEqual((status, said.count("\n")), (1, 1))
        self.assertIn("the block of sale is not what", said)

    def test_check_without_a_run_looks_at_what_the_features_tell_only(self):
        status, said = self.tool("check", run=False)
        self.assertEqual(status, 1)
        self.assertIn("the block of basket is not", said)
        self.assertNotIn("the block of sale", said)

    def test_check_names_a_picture_that_changed(self):
        self.tool("sync")
        (self.shots / "sale-2.png").write_bytes(a_png(200))
        status, said = self.tool("check")
        self.assertEqual(status, 1)
        self.assertIn("pictures/sale-2.png is not the picture of the run", said)
        (self.shots / "sale-2.png").unlink()
        self.assertIn("the run's picture sale-2.png is not in", self.tool("check")[1])

    def test_a_scenario_that_did_not_pass_is_not_told_and_sync_writes_nothing(self):
        before = self.page.read_bytes()
        for verdict in ("failed", "no result", "skipped"):
            self.write("run.json", a_run(sale=verdict))
            status, said = self.tool("sync")
            self.assertEqual(status, 1)
            self.assertIn(f"line 12: the scenario sale did not pass in the run ({verdict}): a manual tells only "
                          "what works", said)
        self.assertEqual(self.page.read_bytes(), before)
        self.assertFalse((self.page.parent / "pictures").exists())

    def test_one_number_shows_that_step_alone(self):
        self.page.write_text(PAGE.replace("paid 2-2", "paid 2"), encoding="utf-8")
        self.assertEqual(self.tool("sync")[0], 0)
        lines = self.lines()
        self.assertEqual(lines[lines.index("<!-- steps: paid 2 -->") + 1], "| 1. Tap PAY |")

    def test_a_run_with_none_of_the_scenarios_says_so_once(self):
        self.tool("sync")
        self.write("run.json", a_run() | {"scenarios": []})
        status, said = self.tool("check")
        self.assertIn("holds none of the scenarios", str(status))
        self.assertEqual(said, "")

    def test_a_scenario_the_run_does_not_hold_is_said(self):
        self.write("run.json", a_run() | {"scenarios": a_run()["scenarios"][:1]})
        self.assertIn("line 20: the run holds no scenario paid", self.tool("sync")[1])

    def test_a_range_outside_the_scenario_is_said(self):
        for wrong in ("0-1", "2-1", "2-9"):
            self.page.write_text(PAGE.replace("paid 2-2", f"paid {wrong}"), encoding="utf-8")
            status, said = self.tool("sync")
            self.assertEqual(status, 1, wrong)
            self.assertIn("the scenario paid has the steps 1 to 2, and the block names", said)

    def test_a_run_without_its_pictures_is_refused(self):
        self.write("run.json", a_run(kept=False))
        status, said = self.tool("sync")
        self.assertEqual(status, 1)
        self.assertIn("the run kept no picture of the step \"Open the shop\": write the run with --screenshots", said)

    def test_a_picture_file_of_another_name_is_refused(self):
        bad = a_run()
        bad["scenarios"][0]["steps"][0]["seen"][1]["file"] = "../../secret.png"
        self.write("run.json", bad)
        status, said = self.tool("sync")
        self.assertEqual(status, 1)
        self.assertIn("the run kept no picture of the step", said)

    def test_a_picture_the_directory_lacks_is_said_before_anything_is_written(self):
        before = self.page.read_bytes()
        (self.shots / "sale-3.png").unlink()
        status, said = self.tool("sync")
        self.assertEqual(status, 1)
        self.assertIn("the run's picture sale-3.png is not in", said)
        self.assertEqual(self.page.read_bytes(), before)

    def problems_of(self, page):
        self.page.write_text(page, encoding="utf-8")
        return self.tool("check", run=False)[1]

    def test_a_feature_without_a_chapter_is_owed_one(self):
        said = self.problems_of(PAGE[:PAGE.index("## The till")])
        self.assertIn("the feature till has no chapter: add <!-- feature: till -->, or say in the code why it has "
                      "none (.chapter = crui::no_chapter<\"why\">)", said)
        self.assertNotIn("lamp", said)  # it says why it has none

    def test_a_feature_that_says_it_has_no_chapter_may_not_have_one(self):
        said = self.problems_of(PAGE + "\n<!-- feature: lamp -->\n<!-- /feature -->\n<!-- steps: lit -->\n"
                                "<!-- /steps -->\n")
        self.assertIn("line 23: the feature lamp says that it has no chapter (nobody uses it): take the reason away "
                      "in the code, or the chapter here", said)

    def test_a_chapter_shows_steps(self):
        said = self.problems_of(PAGE.replace("<!-- steps: paid 2-2 -->\n<!-- /steps -->\n", ""))
        self.assertIn("the chapter of till shows no steps: add <!-- steps: a scenario of it -->", said)

    def test_steps_stand_in_a_chapter_of_a_feature_they_verify(self):
        said = self.problems_of(PAGE.replace("<!-- steps: paid 2-2 -->", "<!-- steps: sale 1-1 -->"))
        self.assertIn("line 20: the steps of sale stand in the chapter of till, and the scenario verifies no case of "
                      "that feature", said)
        said = self.problems_of("<!-- steps: sale -->\n<!-- /steps -->\n" + PAGE)
        self.assertIn("line 1: the steps of sale stand before the first chapter", said)
        # a scenario of two features may stand in the chapter of either
        self.assertNotIn("paid", self.problems_of(PAGE.replace("<!-- steps: sale -->", "<!-- steps: paid -->")))

    def test_names_the_program_has_not_are_said(self):
        said = self.problems_of(PAGE.replace("feature: till", "feature: bank").replace("steps: sale", "steps: sold"))
        self.assertIn("line 17: features.json has no feature bank", said)
        self.assertIn("line 12: features.json has no scenario sold", said)

    def test_a_feature_has_one_chapter(self):
        said = self.problems_of(PAGE + "\n<!-- feature: basket -->\n<!-- /feature -->\n")
        self.assertIn("line 23: the feature basket has a chapter already", said)

    def test_marks_that_do_not_pair_are_said(self):
        said = self.problems_of(PAGE.replace("<!-- /feature -->\n\nPut", "\nPut"))
        self.assertIn("line 7: the block of basket is not closed", said)
        said = self.problems_of(PAGE + "<!-- /steps -->\n")
        self.assertIn("line 22: <!-- /steps --> closes no block of that kind", said)
        said = self.problems_of(PAGE.replace("<!-- /steps -->\n\n## The till", "<!-- /feature -->\n\n## The till"))
        self.assertIn("<!-- /feature --> closes no block of that kind", said)
        said = self.problems_of(PAGE + "<!-- steps: sale -->\n")
        self.assertIn("line 22: the block of sale is not closed", said)

    def test_a_mark_of_another_form_is_said_and_an_ordinary_comment_is_not(self):
        said = self.problems_of(PAGE + "<!-- steps: sale 2- -->\n<!-- note to myself -->\n<!--feature-->\n")
        self.assertIn("line 22: a mark is <!-- feature: name -->", said)
        self.assertEqual(said.count("a mark is"), 1)

    def test_new_writes_a_chapter_for_each_feature_that_has_one(self):
        self.page.unlink()
        self.assertEqual(self.tool("new", "--title", "The shop", run=False)[0], 0)
        self.assertEqual(self.lines(), [
            "# The shop", "",
            "## The basket", "", "<!-- feature: basket -->", "The basket holds what the buyer chose.",
            "<!-- /feature -->", "", "<!-- steps: sale -->", "<!-- /steps -->", "",
            "## The till", "", "<!-- feature: till -->", "The buyer pays at the till.", "<!-- /feature -->", "",
            "<!-- steps: paid -->", "<!-- /steps -->"])
        self.assertEqual(self.tool("sync"), (0, ""))
        self.assertEqual(self.tool("check"), (0, ""))

    def test_new_writes_over_nothing_and_needs_a_title(self):
        self.assertIn("is there already", str(self.tool("new", "--title", "The shop", run=False)[0]))
        self.page.unlink()
        self.assertIn("new needs --title", str(self.tool("new", run=False)[0]))

    def test_the_arguments_that_belong_together(self):
        for given in (["sync", "page.md", "--features", "f.json"],
                      ["check", "page.md"],
                      ["check", "page.md", "--features", "f.json", "--run", "r.json"]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as stopped:
                tool.main(given)
            self.assertEqual(stopped.exception.code, 2, given)

    def test_files_that_cannot_be_read_are_said(self):
        self.write("features.json", {"format": "another"})
        self.assertIn("is no document of the format cppreflectui.features, version 1", str(self.tool("check")[0]))
        self.write("features.json", SHOP)
        self.page.unlink()
        self.assertIn("cannot be read", str(self.tool("check")[0]))

    @unittest.skipUnless(shutil.which("pandoc"), "pandoc is not installed")
    def test_html_is_one_file_with_its_pictures_inside(self):
        self.tool("sync")
        out = self.dir / "manual.html"
        self.assertEqual(tool.main(["html", str(self.page), "--out", str(out)]), 0)
        page = out.read_text(encoding="utf-8")
        self.assertIn("<title>The shop</title>", page)
        self.assertEqual(page.count("data:image/png;base64,"), 5)
        self.assertNotIn("pictures/sale-1.png", page)
        self.assertIn("--screen:", page)

    def test_a_sentence_of_the_program_stays_text_in_the_page(self):
        shop = json.loads(json.dumps(SHOP))
        shop["features"][0]["tells"] = "The basket <b>holds</b>\n\n<script>x</script> & more."
        self.write("features.json", shop)
        run = a_run()
        run["scenarios"][0]["steps"][0]["says"] = 'Open <img src="/etc/passwd"> the\n"shop"'
        self.write("run.json", run)
        self.assertEqual(self.tool("sync"), (0, ""))
        page = self.page.read_text(encoding="utf-8")
        self.assertIn("The basket &lt;b&gt;holds&lt;/b&gt; &lt;script&gt;x&lt;/script&gt; &amp; more.\n", page)
        self.assertIn('| 1. Open &lt;img src="/etc/passwd"&gt; the "shop" |', page)
        self.assertIn('alt="The screen after step 1: Open &lt;img src=&quot;/etc/passwd&quot;&gt; the '
                      '&quot;shop&quot;">', page)
        self.assertNotIn("<script>", page)
        self.assertEqual(self.tool("check"), (0, ""))

    def test_a_sentence_of_the_program_makes_no_mark_of_the_page(self):
        shop = json.loads(json.dumps(SHOP))
        shop["features"][0]["tells"] = "# See [here](https://example.invalid) and ![x](/etc/hosts), *now* `a_b`"
        shop["features"][1]["tells"] = "1. first > second"
        self.write("features.json", shop)
        self.assertEqual(self.tool("sync"), (0, ""))
        page = self.page.read_text(encoding="utf-8")
        self.assertIn("\n\\# See \\[here\\](https://example.invalid) and \\!\\[x\\](/etc/hosts), \\*now\\* "
                      "\\`a\\_b\\`\n", page)
        self.assertIn("\n\\1. first &gt; second\n", page)

    @unittest.skipUnless(shutil.which("pandoc"), "pandoc is not installed")
    def test_html_reads_no_file_but_the_pictures_beside_the_page_and_runs_nothing(self):
        self.tool("sync")
        secret = self.dir / "secret.png"
        secret.write_bytes(a_png(77))
        self.page.write_text(self.page.read_text(encoding="utf-8") + f'''
<img src="{secret}"> ![x](../secret.png) <img src="pictures/../../secret.png">
<link rel="stylesheet" href="file://{secret}">
''', encoding="utf-8")
        out = self.dir / "manual.html"
        self.assertEqual(tool.main(["html", str(self.page), "--out", str(out)]), 0)
        page = out.read_text(encoding="utf-8")
        self.assertNotIn(tool.base64.b64encode(secret.read_bytes()).decode("ascii"), page)
        self.assertEqual(page.count("data:image/png;base64,"), 5)
        self.assertIn("""<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src data:; """
                      """style-src 'unsafe-inline'">""", page)

    def sheet(self, out):
        said = io.StringIO()
        with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
            try:
                status = tool.main(["sheet", str(self.page), "--out", str(out)])
            except SystemExit as stopped:
                status, _ = 1, said.write(str(stopped.code))
        return status, said.getvalue()

    def test_sheet_lays_the_screens_out_as_the_page_does_and_says_each_row(self):
        self.tool("sync")
        out = self.dir / "sheet.png"
        status, said = self.sheet(out)
        self.assertEqual(status, 0)
        rows = [line.strip() for line in said.splitlines() if line.startswith("  row")]
        page = self.lines()
        first = page.index(next(line for line in page if "pictures/sale-1.png" in line)) + 1
        self.assertEqual(rows[0], f"row 1: line {first} of the page: sale-1.png sale-2.png - sale-3.png")
        self.assertEqual(rows[-1].split(": ")[-1], "paid-2.png")
        width, height, lines = sheet.pixels_of(out.read_bytes())
        across, screen_width, screen_height = 4, 8, 1
        self.assertEqual(width, sheet.GAP + across * (screen_width + sheet.GAP))
        self.assertEqual(height, sheet.GAP + len(rows) * (screen_height + sheet.GAP))
        self.assertEqual(lines[0], sheet.PAPER * width)
        shown = lines[sheet.GAP]  # the first row of screens: paper, then the first screen of shade 0
        self.assertEqual(shown[:sheet.GAP * 4], sheet.PAPER * sheet.GAP)
        self.assertEqual(shown[sheet.GAP * 4:sheet.GAP * 4 + 4], bytes(4))
        cell = (screen_width + sheet.GAP) * 4  # bytes from one screen to the next
        third, fourth = sheet.GAP * 4 + 2 * cell, sheet.GAP * 4 + 3 * cell
        self.assertEqual(shown[third:third + screen_width * 4], sheet.PAPER * screen_width)  # step 3 left no picture
        self.assertEqual(shown[fourth:fourth + 4], bytes((2, 2, 2, 2)))  # sale-3.png, of shade 2
        last = lines[-sheet.GAP - 1]  # the last row has one screen: paper stands where the others would
        self.assertEqual(last[(2 * sheet.GAP + screen_width) * 4:], sheet.PAPER * (width - 2 * sheet.GAP - screen_width))

    def test_a_long_manual_is_several_sheets(self):
        self.tool("sync")
        row = next(line for line in self.lines() if "pictures/paid-2.png" in line)
        self.page.write_text("\n".join(self.lines() + [row] * sheet.ROWS_ON_A_SHEET) + "\n", encoding="utf-8")
        status, said = self.sheet(self.dir / "sheet.png")
        self.assertEqual(status, 0)
        self.assertFalse((self.dir / "sheet.png").exists())
        self.assertTrue((self.dir / "sheet-1.png").is_file() and (self.dir / "sheet-2.png").is_file())
        self.assertFalse((self.dir / "sheet-3.png").exists())
        self.assertEqual(said.count("  row 1:"), 2)
        on_the_second = said.count("  row ") - sheet.ROWS_ON_A_SHEET
        self.assertGreater(on_the_second, 0)
        self.assertEqual(sheet.pixels_of((self.dir / "sheet-2.png").read_bytes())[1],
                         sheet.GAP + on_the_second * (1 + sheet.GAP))

    def test_sheet_says_what_it_cannot_show(self):
        self.assertIn("shows no picture", self.sheet(self.dir / "sheet.png")[1])  # before sync
        self.tool("sync")
        (self.page.parent / "pictures" / "sale-2.png").write_bytes(b"no picture")
        (self.page.parent / "pictures" / "sale-3.png").unlink()
        status, said = self.sheet(self.dir / "sheet.png")
        self.assertEqual(status, 1)
        self.assertIn("the picture sale-2.png cannot be shown: it is no PNG file", said)
        self.assertIn("the picture sale-3.png cannot be shown", said)
        self.assertFalse((self.dir / "sheet.png").exists())
        with self.assertRaises(SystemExit) as stopped:
            tool.main(["sheet", str(self.page)])
        self.assertIn("sheet needs --out", str(stopped.exception.code))

    def test_a_line_of_a_picture_is_read_through_each_filter(self):
        above, step = bytes((10, 20, 30, 40)), 2
        self.assertEqual(sheet.unfiltered(bytes((1, 2, 3, 4)), 0, above, step), bytes((1, 2, 3, 4)))
        self.assertEqual(sheet.unfiltered(bytes((1, 2, 3, 4)), 1, above, step), bytes((1, 2, 4, 6)))  # the left
        self.assertEqual(sheet.unfiltered(bytes((1, 2, 3, 250)), 2, above, step), bytes((11, 22, 33, 34)))  # above
        self.assertEqual(sheet.unfiltered(bytes((1, 2, 3, 4)), 3, above, step), bytes((6, 12, 21, 30)))  # their mean
        self.assertEqual(sheet.unfiltered(bytes((1, 2, 3, 4)), 4, above, step), bytes((11, 22, 33, 44)))  # Paeth
        self.assertEqual(sheet.paeth(5, 9, 5), 9)
        self.assertEqual(sheet.paeth(9, 5, 5), 9)
        self.assertEqual(sheet.paeth(5, 5, 9), 5)
        self.assertEqual(sheet.paeth(1, 9, 5), 5)

    def test_a_picture_without_transparency_is_opaque_on_the_sheet(self):
        rows = b"\x00" + bytes((1, 2, 3)) * 2 + b"\x01" + bytes((1, 2, 3, 0, 0, 0))
        head = struct.pack(">IIBBBBB", 2, 2, 8, 2, 0, 0, 0)
        file = report.PNG_SIGNATURE + b"".join(report.png_chunk(kind, data) for kind, data in (
            (b"IHDR", head), (b"IDAT", zlib.compress(rows)), (b"IEND", b"")))
        self.assertEqual(sheet.pixels_of(file), (2, 2, [bytes((1, 2, 3, 255)) * 2] * 2))
        self.assertEqual(sheet.pixels_of(sheet.png_of(2, [bytes((1, 2, 3, 255)) * 2] * 2))[2][1], bytes((1, 2, 3, 255)) * 2)
        for broken, why in ((file[:40], "cut"), (file.replace(head, struct.pack(">IIBBBBB", 2, 2, 16, 2, 0, 0, 0)), "8 bits"),
                            (file.replace(head, struct.pack(">IIBBBBB", 2, 3, 8, 2, 0, 0, 0)), "not its size")):
            with self.assertRaises(ValueError) as refused:
                sheet.pixels_of(broken)
            self.assertIn(why, str(refused.exception))

    def test_html_needs_a_file_to_write(self):
        with self.assertRaises(SystemExit) as stopped:
            tool.main(["html", str(self.page)])
        self.assertIn("html needs --out", str(stopped.exception.code))


if __name__ == "__main__":
    unittest.main()
