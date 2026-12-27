#!/usr/bin/env python3
"""Tests of tools/scenario_report.py."""

import json
import os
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
CHECKED = {"type", "required", "enum", "items", "properties"}
SAYS_NOTHING = {"$schema", "$id", "title", "description"}
TYPES = {"object": dict, "array": list, "string": str, "boolean": bool, "integer": int, "null": type(None)}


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
