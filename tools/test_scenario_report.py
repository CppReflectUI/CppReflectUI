#!/usr/bin/env python3
"""Tests of tools/scenario_report.py."""

import os
import subprocess
import sys
import tempfile
import unittest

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
        program = "print('SCENARIO a'); print('RESULT a 0 passed 0 failed'); raise SystemExit(3)"
        done = self.run_tool("", "--check", "--run", sys.executable, "-c", program)
        self.assertEqual(done.returncode, 1)
        self.assertIn("status 3", done.stdout)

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
