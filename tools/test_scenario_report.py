#!/usr/bin/env python3
"""Tests of tools/scenario_report.py."""

import argparse
import json
import os
import re
import hashlib
import zlib
import struct
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from datetime import datetime, timedelta, timezone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scenario_report as report  # noqa: E402

RUN = """\
I (491) cpu_start: cpu freq: 240000000 Hz
SCENARIO a tap
STEP 1 Tap the button
PASS The button heard one click
FAIL The button heard two clicks
MEASURE clicks 1 clicks
RESULT a tap 1 passed 1 failed
I (900) watch: SCENARIO the grid follows
I (901) watch: STEP 1 Rest a finger on the grid
I (902) watch: PASS Nothing moves under a finger that rests
I (903) watch: RESULT the grid follows 1 passed 0 failed
""".splitlines()


class Reading(unittest.TestCase):
    def test_scenarios_with_their_steps_and_counts(self):
        tap, grid = report.read(RUN)
        self.assertEqual((tap.name, tap.passed, tap.failed, tap.verdict), ("a tap", 1, 1, "failed"))
        self.assertEqual(tap.steps[0].sentence, "Tap the button")
        self.assertEqual([kind for kind, _ in tap.steps[0].seen], ["PASS", "FAIL", "MEASURE"])
        self.assertEqual((grid.name, grid.verdict), ("the grid follows", "passed"))

    def test_a_line_behind_a_log_prefix_is_read(self):
        self.assertEqual(report.read(RUN)[1].steps[0].sentence, "Rest a finger on the grid")

    def test_the_keyword_that_stands_first_wins(self):
        line = "I (5) watch: PASS The wearer reads STEP by step"
        self.assertEqual(report.keyword_of(line), ("PASS", "The wearer reads STEP by step"))

    def test_a_keyword_inside_a_word_is_none(self):
        self.assertEqual(report.keyword_of("BYPASS the MIDSTEP here"), (None, ""))

    def test_a_scenario_without_a_result_did_not_end(self):
        (cut,) = report.read(["SCENARIO cut short", "STEP 1 Swipe", "PASS It moved"])
        self.assertEqual(cut.verdict, "did not end")
        self.assertFalse(report.all_passed([cut]))

    def test_an_expectation_before_any_step_gets_a_step(self):
        (early,) = report.read(["SCENARIO early", "PASS It is there", "RESULT early 1 passed 0 failed"])
        self.assertEqual(early.steps[0].sentence, "Before the first step")
        self.assertEqual(early.passed, 1)

    def test_lines_before_the_first_scenario_are_left_out(self):
        self.assertEqual(report.read(["PASS nobody asked", "STEP 1 nothing"]), [])

    def test_a_step_without_a_number_keeps_its_text(self):
        (s,) = report.read(["SCENARIO s", "STEP Swipe left"])
        self.assertEqual(s.steps[0].sentence, "Swipe left")


class Writing(unittest.TestCase):
    def test_the_report_names_what_did_not_hold(self):
        text = report.write(report.read(RUN))
        self.assertIn("| a tap | failed | 1 | 1 |", text)
        self.assertIn("| the grid follows | passed | 1 | 0 |", text)
        self.assertIn("## a tap: failed", text)
        self.assertIn("1. Tap the button", text)
        self.assertIn("   - **did not hold**: The button heard two clicks", text)
        self.assertIn("   - measured: clicks 1 clicks", text)

    def test_an_empty_run_says_so(self):
        self.assertIn("No scenario said anything.", report.write([]))
        self.assertFalse(report.all_passed([]))

    def test_all_passed(self):
        self.assertTrue(report.all_passed(report.read(RUN[7:])))
        self.assertFalse(report.all_passed(report.read(RUN)))


SKIPPED = """\
RUN 6f9b21d8+ esp32s3_amoled_175
WAY frame 30 ms
SCENARIO A flick of the grid
JOURNEY launcher_flick
SKIPPED a frame takes <too> long
RESULT A flick of the grid 0 passed 0 failed
""".splitlines()


class NewLines(unittest.TestCase):
    def test_the_run_says_its_commit_place_and_way(self):
        run = report.read_run(SKIPPED)
        self.assertEqual((run.commit, run.place, run.way), ("6f9b21d8+", "esp32s3_amoled_175", "frame 30 ms"))

    def test_the_first_run_and_way_hold(self):
        run = report.read_run([*SKIPPED, "RUN abc desk", "WAY another"])
        self.assertEqual((run.commit, run.place, run.way), ("6f9b21d8+", "esp32s3_amoled_175", "frame 30 ms"))

    def test_a_run_line_of_another_form_is_left_out(self):
        run = report.read_run(["RUN mode", "RUN a b c"])
        self.assertEqual((run.commit, run.place), ("", ""))

    def test_a_skipped_scenario_is_neither_held_nor_failed(self):
        (flick,) = report.read(SKIPPED)
        self.assertEqual((flick.journey, flick.verdict, flick.skipped),
                         ("launcher_flick", "skipped", "a frame takes <too> long"))
        self.assertTrue(report.all_passed([flick]))

    def test_a_skipped_scenario_without_a_result_did_not_end(self):
        self.assertEqual(report.read(SKIPPED[:-1])[0].verdict, "did not end")

    def test_the_markdown_report_shows_the_name_and_the_reason(self):
        text = report.write(report.read(SKIPPED))
        self.assertIn("| A flick of the grid (launcher_flick) | skipped: a frame takes <too> long | - | - |", text)
        self.assertIn("## A flick of the grid (launcher_flick): skipped: a frame takes <too> long", text)

    def test_the_html_page_shows_the_name_and_the_reason(self):
        page = report.write_html(report.read(SKIPPED))
        self.assertIn("A flick of the grid (launcher_flick)", page)
        self.assertIn("<span class='skipped'>skipped: a frame takes &lt;too&gt; long</span>", page)

    def test_the_new_lines_are_taken_from_a_console(self):
        said = ["I (1) run: " + line for line in SKIPPED]
        self.assertEqual(report.scenario_lines(Console(said), 100, None, Clock()), SKIPPED)


SCHEMA_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "reference", "run.schema.json")

# The keywords of JSON Schema that the schema of a run uses: these are checked, or say nothing to check.
CHECKED = {"type", "required", "enum", "items", "properties", "additionalProperties", "pattern"}
SAYS_NOTHING = {"$schema", "$id", "title", "description"}
TYPES = {"object": dict, "array": list, "string": str, "boolean": bool, "integer": int, "number": (int, float),
         "null": type(None)}


def is_of(value, name):
    """Whether a value has a type of JSON; a bool is no integer there."""
    return isinstance(value, TYPES[name]) and (name == "boolean" or not isinstance(value, bool))


def type_faults(value, schema, at):
    names = schema.get("type")
    if names is None or any(is_of(value, n) for n in ([names] if isinstance(names, str) else names)):
        return []
    return [f"{at}: not of type {names}"]


def member_faults(value, schema, at):
    found = [f"{at}: no {name}" for name in schema.get("required", []) if name not in value]
    if schema.get("additionalProperties") is False:
        found += [f"{at}: {name} is not known" for name in value if name not in schema.get("properties", {})]
    for name, rule in schema.get("properties", {}).items():
        if name in value:
            found += faults(value[name], rule, f"{at}.{name}")
    return found


def faults(value, schema, at="run"):
    """What of `value` the schema refuses; a keyword this checker does not know is an error."""
    unknown = set(schema) - CHECKED - SAYS_NOTHING
    if unknown:
        raise ValueError(f"the checker does not know {unknown}")
    found = type_faults(value, schema, at)
    if "enum" in schema and value not in schema["enum"]:
        found.append(f"{at}: {value!r} is not one of {schema['enum']}")
    if "pattern" in schema and isinstance(value, str) and not re.search(schema["pattern"], value):
        found.append(f"{at}: {value!r} is not of the form {schema['pattern']}")
    if isinstance(value, dict):
        found += member_faults(value, schema, at)
    if isinstance(value, list) and "items" in schema:
        for i, item in enumerate(value):
            found += faults(item, schema["items"], f"{at}[{i}]")
    return found


def schema_of_a_run():
    with open(SCHEMA_FILE, encoding="utf-8") as file:
        return json.load(file)


def noon():
    return datetime(2026, 12, 27, 12, 8, 55, tzinfo=timezone(timedelta(hours=2)))


def document_of(lines, **said):
    return report.document(report.settle(report.read_run(lines), **said), report.started_at(noon))


# A scenario that took two pictures: what its second step left, and where an expectation did not hold.
PICTURED = ["SCENARIO A pull of the grid", "JOURNEY launcher_pull", "STEP 1 Look at the face", "PASS The face shows the time",
            "SCREEN 1 step", "STEP 2 Pull the grid", "FAIL MAP is at the centre", "SCREEN 2 failure",
            "RESULT A pull of the grid 1 passed 1 failed"]
# The bytes of a file that stands for a picture: the report reads no pixel of it.
PNG = b"\x89PNG\r\n\x1a\n<not a picture>"


class Pictures(unittest.TestCase):
    def kept(self, folder, *names):
        for name in names:
            with open(os.path.join(folder, name), "wb") as file:
                file.write(PNG)
        return folder

    def test_a_picture_belongs_to_the_step_it_was_taken_in(self):
        (pull,) = report.read(PICTURED)
        self.assertEqual(pull.steps[0].seen, [("PASS", "The face shows the time"), ("SCREEN", "1 step")])
        self.assertEqual(pull.steps[1].seen, [("FAIL", "MAP is at the centre"), ("SCREEN", "2 failure")])
        self.assertEqual((pull.passed, pull.failed), (1, 1))

    def test_a_picture_is_named_by_the_scenario_and_its_number(self):
        (pull,) = report.read(PICTURED)
        with tempfile.TemporaryDirectory() as folder:
            self.kept(folder, "launcher_pull-2.png")
            there = report.picture_of(pull, "2 failure", folder)
            self.assertEqual((there.number, there.why, there.file), (2, "failure", "launcher_pull-2.png"))
            self.assertEqual(there.path, os.path.join(folder, "launcher_pull-2.png"))
            self.assertEqual(report.picture_of(pull, "1 step", folder).path, "")  # no such file
        self.assertEqual(report.picture_of(pull, "1 step", None).path, "")

    def test_a_scenario_without_a_name_has_no_picture_file(self):
        (unnamed,) = report.read([line for line in PICTURED if not line.startswith("JOURNEY")])
        with tempfile.TemporaryDirectory() as folder:
            self.kept(folder, "-1.png")
            self.assertEqual(report.picture_of(unnamed, "1 step", folder).file, "")

    def test_a_name_that_is_a_path_names_no_file(self):
        with tempfile.TemporaryDirectory() as folder:
            inside = os.path.join(folder, "pictures")
            os.mkdir(inside)
            self.kept(folder, "secret-1.png")
            for name in ("../secret", os.path.join(folder, "secret"), "a/b", "..", "a b", ""):
                (odd,) = report.read(["SCENARIO odd", f"JOURNEY {name}", "STEP 1 Look", "SCREEN 1 step"])
                there = report.picture_of(odd, "1 step", inside)
                self.assertEqual((there.file, there.path), ("", ""), name)
                self.assertNotIn("<img", report.write_html([odd], inside))

    def test_a_line_of_another_form_is_a_picture_that_was_not_kept(self):
        (pull,) = report.read(PICTURED)
        odd = report.picture_of(pull, "soon", None)
        self.assertEqual((odd.number, odd.file, odd.path, odd.caption), (0, "", "", "the screen"))

    def test_the_markdown_report_links_a_picture_and_says_when_none_was_kept(self):
        with tempfile.TemporaryDirectory() as folder:
            self.kept(folder, "launcher_pull-1.png")
            text = report.write(report.read(PICTURED), folder)
            link = os.path.join(folder, "launcher_pull-1.png")
            self.assertIn(f"   - the screen as the step left it: ![picture 1]({link})", text)
            self.assertIn("   - the screen where it did not hold: picture 2, not kept", text)
        self.assertIn("   - the screen as the step left it: picture 1, not kept", report.write(report.read(PICTURED)))

    def test_a_picture_that_is_not_there_is_lost_evidence(self):
        said = []
        with tempfile.TemporaryDirectory() as folder:
            self.kept(folder, "launcher_pull-1.png")
            self.assertEqual(report.lost_evidence(report.read(PICTURED), folder, said.append), 1)
            self.assertEqual(said, [f"launcher_pull, picture 2 is not in {folder}\n"])
            self.kept(folder, "launcher_pull-2.png")
            self.assertEqual(report.lost_evidence(report.read(PICTURED), folder, said.append), 0)
        self.assertEqual(len(said), 1)  # nothing more was said once both were there

    def test_a_run_that_was_given_no_directory_has_lost_no_picture(self):
        said = []
        self.assertEqual(report.lost_evidence(report.read(PICTURED), None, said.append), 0)
        self.assertEqual(said, [])

    def test_a_scenario_that_took_no_picture_has_lost_none(self):
        quiet = [line for line in PICTURED if not line.startswith("SCREEN")]
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(report.lost_pictures(report.read(quiet), folder), [])

    def test_the_html_page_holds_its_pictures(self):
        with tempfile.TemporaryDirectory() as folder:
            self.kept(folder, "launcher_pull-1.png", "launcher_pull-2.png")
            page = report.write_html(report.read(PICTURED), folder)
        data = report.base64.b64encode(PNG).decode("ascii")
        self.assertEqual(page.count(f"src='data:image/png;base64,{data}'"), 2)
        self.assertIn("<figure class='step'>", page)
        self.assertIn("<figure class='failure'>", page)
        self.assertIn("<figcaption>the screen where it did not hold</figcaption>", page)
        self.assertNotIn(folder, page)  # no link to a file: the page needs no other

    def a_png(self, level, rows=b"\x00" + bytes(4 * 8)):
        """A picture of 8 pixels in a row, as many rows as `rows` holds, compressed at `level`."""
        header = report.struct.pack(">IIBBBBB", 8, len(rows) // 33, 8, 6, 0, 0, 0)
        return report.PNG_SIGNATURE + b"".join(
            report.png_chunk(kind, data) for kind, data in
            ((b"IHDR", header), (b"tEXt", b"a\x00b"), (b"IDAT", report.zlib.compress(rows, level)), (b"IEND", b"")))

    def test_a_picture_in_the_page_is_compressed_again_and_is_the_same_picture(self):
        rows = (b"\x00" + bytes(range(32))) * 64
        loose = self.a_png(0, rows)
        tight = report.smaller(loose)
        self.assertLess(len(tight), len(loose) // 4)
        chunks = list(report.png_chunks(tight))
        self.assertEqual([kind for kind, _ in chunks], [b"IHDR", b"tEXt", b"IDAT", b"IEND"])
        self.assertEqual(chunks[:2], list(report.png_chunks(loose))[:2])
        self.assertEqual(report.zlib.decompress(chunks[2][1]), rows)

    def test_a_picture_of_several_data_chunks_is_joined(self):
        rows = (b"\x00" + bytes(range(32))) * 64
        data = report.zlib.compress(rows, 0)
        half = len(data) // 2
        file = report.PNG_SIGNATURE + report.png_chunk(b"IDAT", data[:half]) + report.png_chunk(b"IDAT", data[half:])
        (only,) = [d for kind, d in report.png_chunks(report.smaller(file)) if kind == b"IDAT"]
        self.assertEqual(report.zlib.decompress(only), rows)

    def test_what_cannot_be_made_smaller_is_left_as_it_is(self):
        tight = self.a_png(9)
        self.assertEqual(report.smaller(tight), tight)  # compressed already
        self.assertEqual(report.smaller(PNG), PNG)  # the signature of a PNG and no chunk: it is cut
        self.assertEqual(report.smaller(b"GIF89a"), b"GIF89a")
        cut = self.a_png(0)[:-6]
        self.assertEqual(report.smaller(cut), cut)
        short = report.PNG_SIGNATURE + b"\x00\x00"
        self.assertEqual(report.smaller(short), short)
        bad = report.PNG_SIGNATURE + report.png_chunk(b"IDAT", b"no zlib stream")
        self.assertEqual(report.smaller(bad), bad)

    def test_the_html_page_says_when_a_picture_was_not_kept(self):
        page = report.write_html(report.read(PICTURED))
        self.assertIn("<li class='SCREEN'>the screen as the step left it: picture 1, not kept</li>", page)
        self.assertNotIn("<img", page)

    def test_the_document_names_a_picture_by_its_file_and_its_hash(self):
        with tempfile.TemporaryDirectory() as folder:
            self.kept(folder, "launcher_pull-2.png")
            kept = report.document(report.settle(report.read_run(PICTURED)), "2026-12-27T10:00:00Z", True, folder)
        first, second = (step["seen"][-1] for step in kept["scenarios"][0]["steps"])
        self.assertEqual(first, {"kind": "screen", "number": 1, "why": "step"})
        self.assertEqual(second, {"kind": "screen", "number": 2, "why": "failure", "file": "launcher_pull-2.png",
                                  "sha256": report.hashlib.sha256(PNG).hexdigest()})
        with open(SCHEMA_FILE, encoding="utf-8") as file:
            self.assertEqual(faults(kept, json.load(file)), [])

    def test_the_junit_output_says_that_a_picture_was_taken(self):
        self.assertIn("   picture: 2 failure", report.output_of(report.read(PICTURED)[0]))

    def test_a_picture_line_is_taken_from_a_console(self):
        said = ["I (1) run: " + line for line in PICTURED]
        self.assertEqual(report.scenario_lines(Console(said), 100, None, Clock()), PICTURED)

    def test_the_command_line_takes_the_directory_of_the_pictures(self):
        tool = os.path.join(os.path.dirname(os.path.abspath(__file__)), "scenario_report.py")
        with tempfile.TemporaryDirectory() as folder:
            self.kept(folder, "launcher_pull-1.png", "launcher_pull-2.png")
            log = os.path.join(folder, "run.log")
            with open(log, "w", encoding="utf-8") as file:
                file.write("\n".join(PICTURED) + "\n")
            page, kept = os.path.join(folder, "page.html"), os.path.join(folder, "run.json")
            done = subprocess.run([sys.executable, tool, "--screenshots", folder, "--html", page, "--json", kept, log],
                                  capture_output=True, text=True, check=True)
            self.assertIn("![picture 2]", done.stdout)
            with open(page, encoding="utf-8") as file:
                self.assertEqual(file.read().count("<img"), 2)
            with open(kept, encoding="utf-8") as file:
                seen = json.load(file)["scenarios"][0]["steps"][1]["seen"]
            self.assertEqual(seen[-1]["file"], "launcher_pull-2.png")


# What a device says for a journey with two pictures: each picture before the line that names it. The screen
# is two pixels in a row, a red one and a blue one, as runs of equal pixels.
SENT = ["SCENARIO A pull of the grid", "JOURNEY launcher_pull", "STEP 1 Look at the face",
        "SCREEN-BEGIN 2 1", "0001F8000001001F", "SCREEN-END 2", "SCREEN 1 step",
        "STEP 2 Pull the grid", "FAIL MAP is at the centre",
        "", "SCREEN-BEGIN 2 1", "I (9) wifi: a line of the log", "0001F8000001001F", "SCREEN-END 2", "SCREEN 2 failure",
        "RESULT A pull of the grid 0 passed 1 failed"]


def frame(shade, width=2, height=1):
    """A PNG of one grey shade, as a frame of a scenario."""
    rows = (b"\0" + bytes([shade]) * width) * height
    head = struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0)
    return report.PNG_SIGNATURE + b"".join(report.png_chunk(kind, data) for kind, data in (
        (b"IHDR", head), (b"IDAT", zlib.compress(rows)), (b"IEND", b"")))


class Clips(unittest.TestCase):
    def kinds(self, clip):
        return [kind for kind, _ in report.png_chunks(clip)]

    def test_frames_become_one_moving_picture(self):
        clip = report.moving([(3, frame(1)), (6, frame(2)), (9, frame(3))], 10)
        self.assertEqual(self.kinds(clip), [b"IHDR", b"acTL", b"fcTL", b"IDAT", b"fcTL", b"fdAT", b"fcTL", b"fdAT",
                                            b"IEND"])
        chunks = list(report.png_chunks(clip))
        self.assertEqual(struct.unpack(">II", chunks[1][1]), (3, 0))  # three frames, played without end
        # The sequence numbers run through the frame heads and the data after the first frame.
        self.assertEqual([struct.unpack(">I", d[:4])[0] for k, d in chunks if k in (b"fcTL", b"fdAT")], [0, 1, 2, 3, 4])
        self.assertEqual(struct.unpack(">IIIIIHHBB", chunks[2][1])[1:7], (2, 1, 0, 0, 30, 1000))
        self.assertEqual(zlib.decompress(chunks[5][1][4:]), b"\0\2\2")

    def test_a_frame_stands_until_the_look_of_the_next_and_the_last_for_a_rest(self):
        self.assertEqual(report.timed([(3, b"a"), (6, b"b"), (30, b"c")], 10),
                         [(b"a", 30), (b"b", 240), (b"c", report.END_MS)])
        self.assertEqual(report.timed([], 10), [])

    def test_equal_neighbours_are_one_frame_with_their_time(self):
        self.assertEqual(report.stills([(b"a", 30), (b"a", 60), (b"b", 30), (b"a", 30)]),
                         [[b"a", 90], [b"b", 30], [b"a", 30]])

    def test_a_frame_that_stands_longer_than_a_frame_may_is_shown_again(self):
        longest = report.LONGEST_MS
        self.assertEqual(report.stills([(b"a", 2 * longest + 5)]), [[b"a", longest], [b"a", longest], [b"a", 5]])
        self.assertEqual(report.stills([(b"a", longest), (b"a", 1)]), [[b"a", longest], [b"a", 1]])

    def test_no_frame_is_no_picture_and_odd_frames_are_refused(self):
        self.assertIsNone(report.moving([], 10))
        with self.assertRaises(ValueError):
            report.moving([(3, frame(1)), (6, frame(1, width=3))], 10)

    def test_frames_are_found_by_name_in_the_order_drawn(self):
        (pull,) = report.read(PICTURED)
        with tempfile.TemporaryDirectory() as folder:
            for name in ("launcher_pull-frame-12.png", "launcher_pull-frame-3.png", "launcher_pull-2.png",
                         "launcher_pull_more-frame-3.png", "launcher_pull-frame-x.png"):
                with open(os.path.join(folder, name), "wb") as file:
                    file.write(frame(1))
            found = [(number, os.path.basename(path)) for number, path in report.frame_files(pull, folder)]
            self.assertEqual(found, [(3, "launcher_pull-frame-3.png"), (12, "launcher_pull-frame-12.png")])
            self.assertEqual(report.frame_files(pull, None), [])
            self.assertEqual(report.frame_files(pull, os.path.join(folder, "none")), [])

    def test_a_clip_is_a_file_beside_the_page_and_named_in_the_document(self):
        (pull,) = scenarios = report.read(PICTURED)
        with tempfile.TemporaryDirectory() as folder:
            for look in (3, 6):
                with open(os.path.join(folder, f"launcher_pull-frame-{look}.png"), "wb") as file:
                    file.write(frame(look))
            clips, complaints = os.path.join(folder, "clips"), []
            report.make_clips(scenarios, folder, clips, 10, complaints.append)
            self.assertEqual((pull.clip, complaints), (os.path.join(clips, "launcher_pull.png"), []))
            with open(pull.clip, "rb") as file:
                made = file.read()
            self.assertEqual(self.kinds(made).count(b"fcTL"), 2)
            page = report.write_html(scenarios, None, folder)
            self.assertIn("<img src='clips/launcher_pull.png'", page)
            entry = report.scenario_entry(pull, "", False)
            self.assertEqual(entry["screencast"], {"file": "launcher_pull.png", "sha256": hashlib.sha256(made).hexdigest()})
            self.assertIn("[The whole scenario as it moved]", report.write(scenarios))

    def test_frames_that_are_no_pictures_are_said_and_make_no_clip(self):
        (pull,) = scenarios = report.read(PICTURED)
        with tempfile.TemporaryDirectory() as folder:
            with open(os.path.join(folder, "launcher_pull-frame-3.png"), "wb") as file:
                file.write(b"no picture")
            complaints = []
            report.make_clips(scenarios, folder, folder, 10, complaints.append)
            self.assertEqual(pull.clip, "")
            self.assertEqual(len(complaints), 1)
            self.assertNotIn("screencast", report.scenario_entry(pull, "", False))
            self.assertNotIn("class='clip'", report.write_html(scenarios))


class Moments(unittest.TestCase):
    def test_a_console_says_when_each_scenario_began_and_ended(self):
        ticks = iter([100.0, 104.5, 104.6, 110.25])
        heard = []
        said = ["boot noise", "SCENARIO A pull", "STEP 1 Look", "RESULT A pull 0 passed 0 failed",
                "SCENARIO A flick", "RESULT A flick 0 passed 0 failed"]
        lines = report.scenario_lines(Console(said), 100, None, Clock(), None, heard, lambda: next(ticks))
        self.assertEqual(heard, [("SCENARIO", 100.0), ("RESULT", 104.5), ("SCENARIO", 104.6), ("RESULT", 110.25)])
        scenarios = report.read(lines)
        report.stamp(scenarios, heard, 98.0)
        self.assertEqual([s.seconds for s in scenarios], [(2.0, 6.5), (6.6, 12.2)])
        self.assertEqual(report.scenario_entry(scenarios[0], "", False)["seconds"], {"from": 2.0, "to": 6.5})

    def test_a_scenario_whose_end_was_not_heard_has_no_seconds(self):
        scenarios = report.read(["SCENARIO A pull", "RESULT A pull 0 passed 0 failed", "SCENARIO A flick"])
        report.stamp(scenarios, [("SCENARIO", 1.0), ("RESULT", 2.0), ("SCENARIO", 3.0)], 0.0)
        self.assertEqual([s.seconds for s in scenarios], [(1.0, 2.0), None])
        self.assertNotIn("seconds", report.scenario_entry(scenarios[1], "", False))

    def test_lines_that_were_not_heard_from_a_console_have_no_seconds(self):
        scenarios = report.read(["SCENARIO A pull", "RESULT A pull 0 passed 0 failed"])
        report.stamp(scenarios, [], 0.0)
        self.assertIsNone(scenarios[0].seconds)
        report.stamp(scenarios, [("RESULT", 2.0)], 0.0)  # an end with no beginning
        self.assertIsNone(scenarios[0].seconds)


class DeviceFilms(unittest.TestCase):
    LINES = ["SCENARIO A pull", "JOURNEY launcher_pull", "RESULT A pull 0 passed 0 failed",
             "SCENARIO A tap", "JOURNEY launcher_tap", "RESULT A tap 0 passed 0 failed",
             "SCENARIO the journeys", "RESULT the journeys 0 passed 0 failed"]

    def test_a_scenario_shows_the_film_cut_for_it(self):
        with tempfile.TemporaryDirectory() as folder:
            films = os.path.join(folder, "films")
            os.makedirs(films)
            with open(os.path.join(films, "launcher_pull.mp4"), "wb") as file:
                file.write(b"a film")
            with open(os.path.join(films, ".mp4"), "wb") as file:  # no scenario without a name takes it
                file.write(b"nobody's")
            scenarios = report.read(self.LINES)
            report.take_films(scenarios, films)
            self.assertEqual([os.path.basename(s.film) for s in scenarios], ["launcher_pull.mp4", "", ""])
            page = report.write_html(scenarios, None, folder)
            self.assertEqual(page.count("<video src='films/launcher_pull.mp4' controls"), 1)
            self.assertEqual(page.count("<video"), 1)
            self.assertIn("[The device, filmed](", report.write(scenarios))
            entry = report.scenario_entry(scenarios[0], "", False)
            self.assertEqual(entry["film"], {"file": "launcher_pull.mp4", "sha256": hashlib.sha256(b"a film").hexdigest()})
            self.assertNotIn("film", report.scenario_entry(scenarios[1], "", False))


class FilmsOfOtherPlaces(unittest.TestCase):
    def test_a_name_that_is_a_path_finds_no_film(self):
        with tempfile.TemporaryDirectory() as folder:
            films = os.path.join(folder, "films")
            os.makedirs(films)
            outside = os.path.join(folder, "outside.mp4")
            with open(outside, "wb") as file:
                file.write(b"not a film of this run")
            for name in ("../outside", outside.removesuffix(".mp4"), "a/b", ""):
                scenarios = report.read(["SCENARIO A pull", f"JOURNEY {name}", "RESULT A pull 0 passed 0 failed"])
                report.take_films(scenarios, films)
                self.assertEqual(scenarios[0].film, "", name)


class DevicePictures(unittest.TestCase):
    def heard(self, said, folder, complaints=None):
        complain = (complaints if complaints is not None else []).append
        sent = report.SentScreens(folder, complain)
        lines = report.scenario_lines(Console(said), 100, None, Clock(), sent)
        return lines, sorted(os.listdir(folder))

    def test_a_picture_becomes_the_file_its_line_names(self):
        with tempfile.TemporaryDirectory() as folder:
            lines, files = self.heard(SENT[:8], folder)
            self.assertEqual(lines, ["SCENARIO A pull of the grid", "JOURNEY launcher_pull", "STEP 1 Look at the face",
                                     "SCREEN 1 step", "STEP 2 Pull the grid"])
            self.assertEqual(files, ["launcher_pull-1.png"])
            with open(os.path.join(folder, files[0]), "rb") as file:
                picture = file.read()
        (rows,) = [d for kind, d in report.png_chunks(picture) if kind == b"IDAT"]
        self.assertEqual(report.zlib.decompress(rows), b"\x00\xff\x00\x00\x00\x00\xff")

    def test_a_broken_picture_is_said_and_not_kept(self):
        with tempfile.TemporaryDirectory() as folder:
            complaints = []
            lines, files = self.heard(SENT, folder, complaints)
            self.assertEqual(files, ["launcher_pull-1.png"])
            self.assertEqual(len(complaints), 1)
            self.assertIn("the picture launcher_pull-2.png arrived broken", complaints[0])
            self.assertEqual([line for line in lines if line.startswith("SCREEN")], ["SCREEN 1 step", "SCREEN 2 failure"])
            report_of = report.write(report.read(lines), folder)
            self.assertIn("the screen where it did not hold: picture 2, not kept", report_of)

    def test_a_picture_whose_end_was_lost_takes_no_line_of_the_scenario(self):
        said = SENT[:5] + SENT[6:8] + ["SCREEN-BEGIN 2 1", "0001F8000001001F", "SCREEN-END 2", "SCREEN 2 step"]
        with tempfile.TemporaryDirectory() as folder:
            lines, files = self.heard(said, folder)
            self.assertEqual(lines[3:], ["SCREEN 1 step", "STEP 2 Pull the grid", "SCREEN 2 step"])
            self.assertEqual(files, ["launcher_pull-2.png"])  # the first has no end: it names no file

    def test_a_picture_with_no_name_or_no_directory_is_not_kept(self):
        with tempfile.TemporaryDirectory() as folder:
            for said in ([SENT[0], *SENT[2:7]], [SENT[0], "JOURNEY ../outside", *SENT[2:7]],
                         [*SENT[:6], "SCREEN first step"], [*SENT[:3], "SCREEN 1 step"]):
                self.assertEqual(self.heard(said, folder)[1], [], said)
            sent = report.SentScreens()
            self.assertEqual(report.scenario_lines(Console(SENT[:7]), 100, None, Clock(), sent)[-1], "SCREEN 1 step")
            self.assertEqual(os.listdir(folder), [])

    def test_a_picture_is_used_once(self):
        said = [*SENT[:7], "SCREEN 2 step"]
        with tempfile.TemporaryDirectory() as folder:
            complaints = []
            self.assertEqual(self.heard(said, folder, complaints)[1], ["launcher_pull-1.png"])
            self.assertEqual(complaints, ["the picture launcher_pull-2.png did not arrive\n"])

    def test_a_picture_of_an_earlier_run_is_never_shown_for_one_that_did_not_come(self):
        with tempfile.TemporaryDirectory() as folder:
            for name in ("launcher_pull-1.png", "launcher_pull-2.png", "launcher_pull-3.png"):
                with open(os.path.join(folder, name), "wb") as file:
                    file.write(b"of an earlier run")
            said = [*SENT, "SCREEN 9 step"]  # 1 arrives, 2 arrives broken, 9 was never sent; 3 is not named
            self.assertEqual(self.heard(said, folder, [])[1], ["launcher_pull-1.png", "launcher_pull-3.png"])
            with open(os.path.join(folder, "launcher_pull-1.png"), "rb") as file:
                self.assertTrue(file.read().startswith(report.PNG_SIGNATURE))

    def test_a_number_that_is_no_plain_digit_names_nothing(self):
        (pull,) = report.read(PICTURED)
        for number in ("\u00b2", "\u0663", "1.5", "-1", ""):
            odd = report.picture_of(pull, f"{number} step", None)
            self.assertEqual((odd.number, odd.file), (0, ""), number)
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(self.heard([*SENT[:6], "SCREEN \u00b2 step"], folder)[1], [])


class Sources(unittest.TestCase):
    def test_a_directory_is_its_logs_in_the_order_of_their_names(self):
        with tempfile.TemporaryDirectory() as folder:
            for name, title in (("b.log", "second"), ("a.log", "first"), ("c.txt", "no log")):
                with open(os.path.join(folder, name), "w", encoding="utf-8") as file:
                    file.write(f"SCENARIO {title}\nRESULT {title} 0 passed 0 failed\n")
            os.mkdir(os.path.join(folder, "inner.log"))
            names = [os.path.basename(path) for path in report.files_of(folder)]
            self.assertEqual(names, ["a.log", "b.log", "inner.log"])
            os.rmdir(os.path.join(folder, "inner.log"))
            single = os.path.join(folder, "c.txt")
            self.assertEqual(report.files_of(single), [single])
            titles = [s.name for s in report.read(report.lines_of([folder, single]))]
            self.assertEqual(titles, ["first", "second", "no log"])

    def test_the_commit_of_a_tree_says_when_files_had_changed(self):
        clean = {"rev-parse": "6f9b21d8", "status": ""}
        changed = {"rev-parse": "6f9b21d8", "status": " M file"}
        self.assertEqual(report.commit_of(".", lambda _, word, *rest: clean[word]), "6f9b21d8")
        self.assertEqual(report.commit_of(".", lambda _, word, *rest: changed[word]), "6f9b21d8+")
        self.assertEqual(report.commit_of(".", lambda *_: None), "")

    def test_a_directory_that_is_no_tree_has_no_commit(self):
        with tempfile.TemporaryDirectory() as folder:
            self.assertIsNone(report.git(os.path.join(folder, "none"), "rev-parse", "--short", "HEAD"))

    def test_a_tree_says_its_commit_and_whether_files_changed(self):
        # A tree of its own: the checkout of the tests may be one git refuses to read, as in a container.
        with tempfile.TemporaryDirectory() as folder:
            def git(*words):
                subprocess.run(["git", "-C", folder, "-c", "user.name=test", "-c", "user.email=test@example.invalid",
                                "-c", "commit.gpgsign=false", *words], check=True, capture_output=True)
            git("init", "-q")
            with open(os.path.join(folder, "file"), "w", encoding="utf-8") as file:
                file.write("first\n")
            git("add", "file")
            git("commit", "-q", "-m", "first")
            self.assertRegex(report.commit_of(folder), r"^[0-9a-f]{7,}$")
            with open(os.path.join(folder, "file"), "w", encoding="utf-8") as file:
                file.write("changed\n")
            self.assertRegex(report.commit_of(folder), r"^[0-9a-f]{7,}\+$")


class Document(unittest.TestCase):
    def test_the_time_is_written_in_utc(self):
        self.assertEqual(report.started_at(noon), "2026-12-27T10:08:55Z")

    def test_the_run_and_its_scenarios(self):
        kept = document_of(SKIPPED)
        self.assertEqual(set(kept), {"$schema", "format", "version", "commit", "changed_files", "place", "started",
                                     "scenarios"})
        self.assertEqual({k: kept[k] for k in ("format", "version", "commit", "changed_files", "place", "started")},
                         {"format": "cppreflectui.run", "version": 1, "commit": "6f9b21d8", "changed_files": True,
                          "place": "esp32s3_amoled_175", "started": "2026-12-27T10:08:55Z"})
        self.assertEqual(kept["scenarios"], [{"name": "launcher_flick", "title": "A flick of the grid",
                                              "way": "frame 30 ms", "verdict": "skipped", "held": 0, "failed": 0,
                                              "reason": "a frame takes <too> long", "steps": []}])

    def test_a_step_holds_what_was_expected_and_measured(self):
        tap = document_of(RUN)["scenarios"][0]
        self.assertEqual((tap["name"], tap["title"], tap["verdict"], tap["held"], tap["failed"]),
                         ("", "a tap", "failed", 1, 1))
        self.assertEqual(tap["steps"], [{"says": "Tap the button", "seen": [
            {"kind": "expected", "says": "The button heard one click", "held": True},
            {"kind": "expected", "says": "The button heard two clicks", "held": False},
            {"kind": "measured", "name": "clicks", "value": 1, "unit": "clicks"}]}])
        self.assertNotIn("reason", tap)

    def test_a_measured_line_is_split_at_its_number(self):
        cases = {"LVGL's heap in use -12 bytes": ("LVGL's heap in use", -12, "bytes"),
                 "the 2 tiles 5 px": ("the 2 tiles", 5, "px"),
                 "places 3": ("places", 3, ""),
                 "speed 905 px a second": ("speed", 905, "px a second"),
                 "a line that was cu": ("a line that was cu", None, "")}
        for text, (name, value, unit) in cases.items():
            self.assertEqual(report.measured(text), {"kind": "measured", "name": name, "value": value, "unit": unit})

    def test_the_other_verdicts(self):
        lines = ["SCENARIO idle", "RESULT idle 0 passed 0 failed", "SCENARIO cut", "PASS a"]
        self.assertEqual([s["verdict"] for s in document_of(lines)["scenarios"]], ["nothing expected", "no result"])

    def test_the_options_fill_only_what_the_lines_did_not_say(self):
        kept = document_of(RUN, commit="abc+", place="board", way="slow")
        self.assertEqual((kept["commit"], kept["changed_files"], kept["place"], kept["scenarios"][0]["way"]),
                         ("abc", True, "board", "slow"))
        said = document_of(SKIPPED, commit="abc", place="board", way="slow")
        self.assertEqual((said["commit"], said["place"], said["scenarios"][0]["way"]),
                         ("6f9b21d8", "esp32s3_amoled_175", "frame 30 ms"))

    def test_a_run_that_says_nothing_happened_on_the_desk(self):
        kept = document_of(RUN)
        self.assertEqual((kept["commit"], kept["changed_files"], kept["place"]), ("", False, "desk"))

    def test_a_document_conforms_to_its_schema(self):
        run = report.settle(report.read_run([*SKIPPED, *RUN, "MEASURE cut"]))
        for with_steps in (True, False):
            kept = report.document(run, report.started_at(noon), with_steps)
            self.assertEqual(faults(kept, schema_of_a_run()), [])
            self.assertEqual(["steps" in s for s in kept["scenarios"]], [with_steps] * len(run.scenarios))
        self.assertEqual(kept["$schema"], schema_of_a_run()["$id"])

    def test_a_document_with_a_screencast_a_film_and_seconds_conforms(self):
        run = report.settle(report.read_run(RUN))
        with tempfile.TemporaryDirectory() as folder:
            for member, name in (("clip", "moved.png"), ("film", "filmed.mp4")):
                setattr(run.scenarios[0], member, os.path.join(folder, name))
                with open(os.path.join(folder, name), "wb") as file:
                    file.write(name.encode())
            run.scenarios[0].seconds = (2.0, 6.5)
            kept = report.document(run, report.started_at(noon))
        first = kept["scenarios"][0]
        self.assertEqual((first["screencast"]["file"], first["film"]["file"], first["seconds"]),
                         ("moved.png", "filmed.mp4", {"from": 2.0, "to": 6.5}))
        self.assertEqual(faults(kept, schema_of_a_run()), [])
        first["film"]["sha256"] = "not a hash"
        first["screencast"]["path"] = "/a/place/on/a/machine"
        first["seconds"]["to"] = "late"
        self.assertEqual(faults(kept, schema_of_a_run()),
                         ["run.scenarios[0].seconds.to: not of type number",
                          "run.scenarios[0].screencast: path is not known",
                          "run.scenarios[0].film.sha256: 'not a hash' is not of the form ^[0-9a-f]{64}$"])

    def test_the_schema_refuses_what_is_wrong_and_takes_what_is_new(self):
        kept = document_of(RUN)
        kept["a new member"] = 1
        self.assertEqual(faults(kept, schema_of_a_run()), [])
        kept["scenarios"][0]["verdict"] = "fine"
        kept["scenarios"][0]["held"] = True
        del kept["place"]
        self.assertEqual(len(faults(kept, schema_of_a_run())), 3)


def suite_of(lines, **said):
    return ET.fromstring(report.write_junit(report.settle(report.read_run(lines), **said)).encode("utf-8"))


class JUnit(unittest.TestCase):
    def test_one_suite_named_by_the_place_and_one_case_for_each_scenario(self):
        suite = suite_of([*SKIPPED, *RUN, "SCENARIO idle", "RESULT idle 0 passed 0 failed", "SCENARIO cut"])
        self.assertEqual({k: suite.get(k) for k in ("name", "tests", "failures", "errors", "skipped")},
                         {"name": "esp32s3_amoled_175", "tests": "5", "failures": "1", "errors": "2", "skipped": "1"})
        self.assertEqual([(c.get("classname"), c.get("name")) for c in suite][:2],
                         [("esp32s3_amoled_175", "launcher_flick (frame 30 ms)"),
                          ("esp32s3_amoled_175", "a tap (frame 30 ms)")])

    def test_what_did_not_pass_says_why(self):
        suite = suite_of([*SKIPPED, *RUN, "SCENARIO idle", "RESULT idle 0 passed 0 failed", "SCENARIO cut"])
        said = [[(e.tag, e.get("message")) for e in case if e.tag != "system-out"] for case in suite]
        self.assertEqual(said, [[("skipped", "a frame takes <too> long")],
                                [("failure", "The button heard two clicks")], [],
                                [("error", "nothing expected")], [("error", "no result")]])

    def test_the_steps_are_the_output_of_the_case(self):
        tap = suite_of(RUN)[0]
        self.assertEqual(tap.get("name"), "a tap")
        self.assertEqual(tap.findtext("system-out").splitlines()[:3],
                         ["1. Tap the button", "   held: The button heard one click",
                          "   did not hold: The button heard two clicks"])

    def test_what_xml_cannot_hold_is_left_out(self):
        (case,) = suite_of(["SCENARIO a\x1b[0m", "FAIL red\x00 <&>", "RESULT a 0 passed 1 failed"])
        self.assertEqual(case.get("name"), "a[0m")
        self.assertEqual(case.find("failure").get("message"), "red <&>")


class Console:
    """A device's console that says the given lines, then nothing."""

    def __init__(self, lines):
        self.lines = [line.encode() + b"\r\n" for line in lines]
        self.read = 0

    def readline(self):
        self.read += 1
        return self.lines.pop(0) if self.lines else b""


class Clock:
    """Moves on by a second each time it is asked."""

    def __init__(self):
        self.at = 0

    def __call__(self):
        self.at += 1
        return self.at


class Device(unittest.TestCase):
    SAID = ["I (12) wifi: joining a network", "I (20) watch: SCENARIO start", "PASS Wi-Fi started",
            "E (30) net: something private", "RESULT start 1 passed 0 failed", "SCENARIO later"]

    def test_only_the_lines_of_scenarios_are_taken_and_without_their_prefix(self):
        lines = report.scenario_lines(Console(self.SAID), 100, None, Clock())
        self.assertEqual(lines, ["SCENARIO start", "PASS Wi-Fi started", "RESULT start 1 passed 0 failed", "SCENARIO later"])

    def test_the_prefix_is_cut_at_the_keyword_that_was_read(self):
        console = Console(["XPASS PASS Press STEP by step"])
        self.assertEqual(report.scenario_lines(console, 3, None, Clock()), ["PASS Press STEP by step"])

    def test_the_reading_stops_at_the_result_of_the_named_scenario(self):
        console = Console(self.SAID)
        lines = report.scenario_lines(console, 100, "start", Clock())
        self.assertEqual(lines[-1], "RESULT start 1 passed 0 failed")
        self.assertEqual(console.read, 5)

    def test_the_result_of_another_scenario_does_not_stop_it(self):
        self.assertEqual(len(report.scenario_lines(Console(self.SAID), 100, "star", Clock())), 4)

    def test_a_line_is_sent_after_the_device_had_time_to_start(self):
        happened = []

        class Port:
            def write(self, sent):
                happened.append(sent)

        report.send_line(Port(), "g", 15, sleep=lambda seconds: happened.append(seconds))
        self.assertEqual(happened, [15, b"g\n"])

    def test_a_silent_console_is_read_for_the_seconds_given_and_no_longer(self):
        console = Console([])
        self.assertEqual(report.scenario_lines(console, 5, "start", Clock()), [])
        self.assertEqual(console.read, 4)

    def each(self, names, said, seconds=100, note=None, starts=None):
        """What --each reads of a device that says `said[name]` for the scenario it is asked for. `starts`
        holds, for a name, what the device says at each of its starts before it says `said[name]`."""
        asked, heard, self.kept, self.complaints = [], [], [], []
        starts = starts or {}

        class Restarted(Console):
            def __enter__(self):
                return self

            def __exit__(self, *left):
                return False

            def write(self, sent):
                asked.append(sent)
                name = sent.decode().split()[1]
                says = starts[name].pop(0) if starts.get(name) else said.get(name, ["I (1) boot"])
                self.lines = [line.encode() + b"\r\n" for line in says]

        lines = report.lines_of_each(names, lambda: Restarted([]), "g", 0, seconds, heard=heard, clock=lambda: 7,
                                     now=Clock(), sleep=lambda seconds: None, keep=self.kept.append,
                                     complain=self.complaints.append, begins=12, note=note)
        return lines, asked, heard

    def test_each_scenario_is_asked_of_a_device_started_again_and_read_to_its_result(self):
        said = {"a": ["SCENARIO A", "JOURNEY a", "PASS ok", "RESULT A 1 passed 0 failed", "SCENARIO late"],
                "b": ["SCENARIO B", "JOURNEY b", "FAIL no", "RESULT B 0 passed 1 failed"]}
        lines, asked, _ = self.each(["a", "b"], said)
        self.assertEqual(asked, [b"g a\n", b"g b\n"])
        self.assertEqual([(s.journey, s.verdict) for s in report.read(lines)], [("a", "passed"), ("b", "failed")])

    def test_a_scenario_the_device_never_began_is_listed_as_one_that_did_not_end(self):
        lines, _, heard = self.each(["gone", "a"], {"a": ["SCENARIO A", "JOURNEY a", "PASS ok", "RESULT A 1 passed 0 failed"]}, 9)
        read = report.read(lines)
        self.assertEqual([(s.journey, s.ended) for s in read], [("gone", False), ("a", True)])
        self.assertFalse(report.all_passed(read))
        self.assertEqual([keyword for keyword, _ in heard], ["SCENARIO", "SCENARIO", "RESULT"])

    def test_a_scenario_that_hangs_is_given_up_after_its_seconds_and_the_next_is_asked(self):
        said = {"hangs": ["SCENARIO H", "JOURNEY hangs", "PASS ok"], "a": ["SCENARIO A", "JOURNEY a", "RESULT A 0 passed 0 failed"]}
        lines, asked, _ = self.each(["hangs", "a"], said, 9)
        self.assertEqual(len(asked), 2)
        self.assertEqual([s.ended for s in report.read(lines)], [False, True])

    def test_a_device_that_spoke_and_began_nothing_is_started_once_more(self):
        said = {"a": ["rst:0x15 boot:0x2b", "SCENARIO A", "JOURNEY a", "PASS ok", "RESULT A 1 passed 0 failed"]}
        lines, asked, heard = self.each(["a"], said, starts={"a": [["rst:0x15 boot:0x23", "waiting for download"]]})
        self.assertEqual(asked, [b"g a\n", b"g a\n"])
        self.assertEqual([(s.journey, s.verdict) for s in report.read(lines)], [("a", "passed")])
        self.assertEqual([keyword for keyword, _ in heard], ["SCENARIO", "RESULT"])
        self.assertIn("began nothing when asked for a, at start 1 of 2", self.complaints[0])

    def test_a_device_that_began_nothing_twice_is_asked_for_the_next_scenario(self):
        said = {"b": ["SCENARIO B", "JOURNEY b", "RESULT B 0 passed 0 failed"]}
        lines, asked, _ = self.each(["a", "b"], said)
        self.assertEqual(asked, [b"g a\n", b"g a\n", b"g b\n"])
        self.assertEqual([(s.journey, s.ended) for s in report.read(lines)], [("a", False), ("b", True)])

    def test_a_scenario_that_began_gets_its_whole_time(self):
        lines, asked, _ = self.each(["a"], {"a": ["SCENARIO A", "JOURNEY a"]}, 30)
        self.assertEqual(asked, [b"g a\n"])
        self.assertFalse(report.read(lines)[0].ended)

    def test_the_reading_ends_early_only_when_nothing_began(self):
        quiet, begun = Console(["I (1) boot"]), Console(["SCENARIO A"])
        report.scenario_lines(quiet, 30, report.ANY, Clock(), begins=4)
        report.scenario_lines(begun, 30, report.ANY, Clock(), begins=4)
        self.assertLess(quiet.read, begun.read)

    def test_what_a_start_said_is_kept_beside_its_scenario_as_a_comment(self):
        said = {"a": ["rst:0x15 boot:0x2b", "I (9) wifi: up", "SCENARIO A", "JOURNEY a", "PASS ok",
                      "RESULT A 1 passed 0 failed"]}
        lines, _, _ = self.each(["a"], said, note=re.compile("rst:|RESULT"),
                                starts={"a": [["rst:0x15 boot:0x23", "waiting for download"]]})
        self.assertEqual(self.kept[0][:2], ["# a, start 1: rst:0x15 boot:0x23", "# a, start 2: rst:0x15 boot:0x2b"])
        self.assertEqual(self.kept[0][2:], lines)
        self.assertEqual(report.read(self.kept[0])[0].verdict, "passed")

    def test_the_end_of_a_run_of_each_leaves_what_its_log_kept(self):
        with tempfile.TemporaryDirectory() as folder:
            log = os.path.join(folder, "run.log")
            kept = ["# a, start 1: rst:0x15 boot:0x2b", "SCENARIO A", "RESULT A 0 passed 0 failed"]
            report.kept_in(log)(kept)
            report.write_log(argparse.Namespace(log=log, run=None, port="/dev/board", each=["a"]), kept[1:])
            with open(log, encoding="utf-8") as file:
                self.assertEqual(file.read().splitlines(), kept)

    def test_the_log_of_any_other_run_is_its_lines(self):
        with tempfile.TemporaryDirectory() as folder:
            log = os.path.join(folder, "run.log")
            files, one_reading = argparse.Namespace(run=None, port=None, each=None), argparse.Namespace(
                run=None, port="/dev/board", each=None)
            a_program = argparse.Namespace(run=["./program"], port="/dev/board", each=["a"])  # --run is read first
            for run in (files, one_reading, a_program):
                run.log = log
                report.write_log(run, ["SCENARIO A"])
                with open(log, encoding="utf-8") as file:
                    self.assertEqual(file.read(), "SCENARIO A\n")
                os.remove(log)
            files.log = None
            report.write_log(files, ["SCENARIO A"])
            self.assertEqual(os.listdir(folder), [])

    def test_the_lines_of_each_scenario_are_kept_as_it_ends(self):
        said = {"a": ["SCENARIO A", "JOURNEY a", "RESULT A 0 passed 0 failed"]}
        lines, _, _ = self.each(["a", "gone"], said, 9)
        self.assertEqual([len(part) for part in self.kept], [3, 2])
        self.assertEqual([line for part in self.kept for line in part], lines)

    def test_a_device_that_says_nothing_at_all_is_not_asked_again(self):
        lines, asked, heard = self.each(["a", "b", "c"], {"a": []}, 9)
        self.assertEqual(asked, [b"g a\n"])
        self.assertEqual([(s.journey, s.ended) for s in report.read(lines)], [("a", False), ("b", False), ("c", False)])
        self.assertEqual(len(heard), 3)
        self.assertIn("said nothing when asked for a", self.complaints[0])

    def test_the_log_is_emptied_and_then_grows(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "run.log")
            report.save(path, "old\n")
            add = report.kept_in(path)
            add(["a", "b"])
            add(["c"])
            with open(path, encoding="utf-8") as file:
                self.assertEqual(file.read(), "a\nb\nc\n")
        self.assertIsNone(report.kept_in(None))

    def test_a_named_scenario_must_have_said_its_result(self):
        cut = report.read(["SCENARIO start", "PASS Wi-Fi started"])
        self.assertFalse(report.said_its_result(cut, "start"))
        self.assertFalse(report.said_its_result(report.read(self.SAID[1:]), "later"))
        self.assertTrue(report.said_its_result(report.read(self.SAID[1:]), "start"))
        self.assertTrue(report.said_its_result(cut, None))


class CommandLine(unittest.TestCase):
    tool = os.path.join(os.path.dirname(os.path.abspath(__file__)), "scenario_report.py")

    def run_tool(self, text, *args):
        return subprocess.run([sys.executable, self.tool, *args], input=text, capture_output=True, text=True, check=False)

    def test_check_fails_for_a_failed_expectation(self):
        done = self.run_tool("\n".join(RUN), "--check")
        self.assertEqual(done.returncode, 1)
        self.assertIn("# Scenarios", done.stdout)

    def test_check_passes_when_all_held(self):
        self.assertEqual(self.run_tool("\n".join(RUN[7:]), "--check").returncode, 0)

    def test_check_fails_for_a_scenario_that_expected_nothing_and_names_it(self):
        done = self.run_tool("SCENARIO idle\nSTEP 1 wait\nRESULT idle 0 passed 0 failed", "--check")
        self.assertEqual(done.returncode, 1)
        self.assertIn("idle: nothing expected", done.stderr)
        self.assertIn("| idle | nothing expected | 0 | 0 |", done.stdout)

    def test_check_passes_a_skipped_scenario(self):
        done = self.run_tool("\n".join(SKIPPED), "--check")
        self.assertEqual((done.returncode, done.stderr), (0, ""))

    def test_without_check_the_status_is_zero(self):
        self.assertEqual(self.run_tool("\n".join(RUN)).returncode, 0)

    def test_run_reads_what_a_program_prints_and_keeps_it(self):
        with tempfile.TemporaryDirectory() as folder:
            log = os.path.join(folder, "run.log")
            program = "print('SCENARIO a'); print('PASS ok'); print('RESULT a 1 passed 0 failed')"
            done = self.run_tool("", "--check", "--log", log, "--run", sys.executable, "-c", program)
            self.assertEqual(done.returncode, 0, done.stdout)
            with open(log, encoding="utf-8") as file:
                self.assertIn("PASS ok", file.read())

    def test_a_program_that_ends_with_another_status_fails_the_check(self):
        program = "print('SCENARIO a'); print('PASS ok'); print('RESULT a 1 passed 0 failed'); raise SystemExit(3)"
        done = self.run_tool("", "--check", "--run", sys.executable, "-c", program)
        self.assertEqual(done.returncode, 1)
        self.assertIn("status 3", done.stdout)

    def test_until_fails_the_check_for_a_scenario_that_never_spoke(self):
        done = self.run_tool("\n".join(RUN[7:]), "--check", "--until", "start")
        self.assertEqual(done.returncode, 1)
        self.assertIn("The scenario start did not say its result.", done.stdout)

    def test_the_document_is_written_with_and_without_steps(self):
        with tempfile.TemporaryDirectory() as folder:
            full, short = os.path.join(folder, "run.json"), os.path.join(folder, "evidence.json")
            self.run_tool("\n".join(RUN), "--json", full, "--commit", "abc", "--place", "board", "--way", "slow")
            done = self.run_tool("\n".join(RUN), "--json", short, "--without-steps")
            with open(full, encoding="utf-8") as file:
                kept = json.load(file)
            with open(short, encoding="utf-8") as file:
                evidence = json.load(file)
        self.assertEqual((kept["commit"], kept["place"], kept["scenarios"][0]["way"]), ("abc", "board", "slow"))
        self.assertRegex(kept["started"], r"^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$")
        self.assertIn("steps", kept["scenarios"][0])
        self.assertNotIn("steps", evidence["scenarios"][0])
        self.assertEqual(faults(evidence, schema_of_a_run()), [])
        self.assertEqual((done.returncode, done.stderr), (0, ""))

    def test_junit_is_written_to_its_file(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "junit.xml")
            done = self.run_tool("\n".join(RUN), "--junit", path, "--place", "board")
            suite = ET.parse(path).getroot()
        self.assertEqual((done.returncode, suite.tag, suite.get("name"), len(suite)), (0, "testsuite", "board", 2))

    def test_the_html_page_is_written_with_its_text_escaped(self):
        with tempfile.TemporaryDirectory() as folder:
            page = os.path.join(folder, "report.html")
            self.run_tool("SCENARIO <b>\nSTEP 1 go\nFAIL a < b\nRESULT <b> 0 passed 1 failed", "--html", page)
            with open(page, encoding="utf-8") as file:
                text = file.read()
        self.assertIn("&lt;b&gt;", text)
        self.assertIn("did not hold: a &lt; b", text)
        self.assertNotIn("<b>", text)


if __name__ == "__main__":
    unittest.main()
