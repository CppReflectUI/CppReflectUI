#!/usr/bin/env python3
"""Unit tests of tools/nightly_issue.py, with no network and no `gh`: python3 tools/test_nightly_issue.py"""

import contextlib
import io
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

TOOLS = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))

import nightly_issue as nightly  # noqa: E402

REPO = "owner/name"
RUN_URL = "https://example.invalid/run/7"
DATE = "2026-12-21"
CHECKS = nightly.KINDS["checks"]
MUTATION = nightly.KINDS["mutation"]
FAILED_JOBS = {"host": {"result": "success"}, "web-browser": {"result": "failure"}, "cost": {"result": "cancelled"},
               "arm": {"result": "skipped"}}


def issue(number, kind=None, body=None):
    """An open issue as `gh issue list --json number,body` gives it: the marker of `kind` first in its body."""
    return {"number": number, "body": (kind.marker + "\nThe nightly run failed.") if kind else body}


class Decide(unittest.TestCase):
    def test_a_failed_night_comments_on_the_open_issue_of_its_kind(self):
        actions = nightly.decide(CHECKS, True, [issue(12, CHECKS)], "night")
        self.assertEqual(actions, [nightly.Action(nightly.COMMENT, 12, "night")])

    def test_a_failed_night_opens_an_issue_when_none_is_open(self):
        actions = nightly.decide(CHECKS, True, [], "night")
        self.assertEqual([(a.verb, a.number) for a in actions], [(nightly.OPEN, None)])

    def test_the_new_issue_starts_with_the_marker_and_holds_the_night_and_the_text(self):
        body = nightly.decide(CHECKS, True, [], "night line", "how to triage")[0].body
        self.assertEqual(body.splitlines()[0], CHECKS.marker)
        self.assertIn("night line", body)
        self.assertIn(nightly.STAYS_OPEN, body)
        self.assertTrue(body.endswith("how to triage"))

    def test_a_new_issue_without_extra_text_ends_with_what_it_is_for(self):
        self.assertTrue(nightly.decide(CHECKS, True, [], "night")[0].body.endswith(nightly.STAYS_OPEN))

    def test_a_failed_night_comments_on_the_oldest_of_two_open_issues(self):
        issues = [issue(40, CHECKS), issue(12, CHECKS)]
        self.assertEqual(nightly.decide(CHECKS, True, issues, "night"), [nightly.Action(nightly.COMMENT, 12, "night")])

    def test_an_open_issue_of_the_other_kind_is_not_the_issue_of_this_one(self):
        actions = nightly.decide(CHECKS, True, [issue(5, MUTATION)], "night")
        self.assertEqual([(a.verb, a.number) for a in actions], [(nightly.OPEN, None)])

    def test_an_issue_with_no_marker_or_no_body_is_never_found(self):
        issues = [issue(1, body="The nightly run failed: a URL"), issue(2, body=None), issue(3, body="")]
        self.assertEqual(nightly.open_issues_of(CHECKS, issues), [])

    def test_a_clean_night_closes_the_open_issue_with_the_comment(self):
        actions = nightly.decide(CHECKS, False, [issue(12, CHECKS), issue(5, MUTATION)], "passed")
        self.assertEqual(actions, [nightly.Action(nightly.CLOSE, 12, "passed")])

    def test_a_clean_night_closes_each_open_issue_of_the_kind_and_no_other(self):
        issues = [issue(40, CHECKS), issue(5, MUTATION), issue(12, CHECKS)]
        self.assertEqual([a.number for a in nightly.decide(CHECKS, False, issues, "passed")], [12, 40])

    def test_a_clean_night_with_no_open_issue_does_nothing(self):
        self.assertEqual(nightly.decide(CHECKS, False, [issue(5, MUTATION)], "passed"), [])
        self.assertEqual(nightly.decide(CHECKS, False, [], "passed"), [])

    def test_the_markers_are_distinct_and_hidden(self):
        self.assertEqual(CHECKS.marker, "<!-- nightly: checks -->")
        self.assertEqual(MUTATION.marker, "<!-- nightly: mutation -->")
        self.assertNotIn(MUTATION.marker, CHECKS.marker)
        self.assertNotEqual(CHECKS.title, MUTATION.title)


class Needs(unittest.TestCase):
    def test_the_failed_jobs_are_the_failed_and_the_cancelled_ones_sorted(self):
        results = nightly.parse_needs(json.dumps(FAILED_JOBS))
        self.assertEqual(nightly.failing_jobs(results), ["cost", "web-browser"])

    def test_a_comment_lists_the_failed_jobs(self):
        results = nightly.parse_needs(json.dumps(FAILED_JOBS))
        self.assertEqual(nightly.night_comment(True, DATE, RUN_URL, results),
                         f"The nightly run of {DATE} failed: {RUN_URL}\nFailed: cost, web-browser")

    def test_broken_json_gives_a_comment_without_the_line(self):
        for text in ("{not json", "", None, "[1, 2]", "42", '"text"'):
            with self.subTest(text=text):
                results = nightly.parse_needs(text)
                self.assertIsNone(results)
                self.assertEqual(nightly.night_comment(True, DATE, RUN_URL, results),
                                 f"The nightly run of {DATE} failed: {RUN_URL}")

    def test_an_empty_object_gives_a_comment_without_the_line(self):
        results = nightly.parse_needs("{}")
        self.assertEqual(results, {})
        self.assertNotIn("Failed:", nightly.night_comment(True, DATE, RUN_URL, results))

    def test_an_entry_that_is_no_job_is_left_out(self):
        results = nightly.parse_needs('{"a": "failure", "b": {"result": "failure"}, "c": {}}')
        self.assertEqual(results, {"b": "failure", "c": None})
        self.assertEqual(nightly.failing_jobs(results), ["b"])

    def test_the_comment_of_a_clean_night_names_the_date_and_the_run_on_one_line(self):
        comment = nightly.night_comment(False, DATE, RUN_URL, {})
        self.assertEqual(comment.count("\n"), 0)
        self.assertIn(DATE, comment)
        self.assertIn(RUN_URL, comment)
        self.assertIn("passed", comment)

    def test_a_given_verdict_ignores_the_jobs(self):
        self.assertTrue(nightly.is_failed(nightly.FAILED, None))
        self.assertFalse(nightly.is_failed(nightly.CLEAN, {"a": "failure"}))

    def test_auto_reads_the_verdict_from_the_jobs(self):
        self.assertTrue(nightly.is_failed(nightly.AUTO, {"a": "success", "b": "cancelled"}))
        self.assertFalse(nightly.is_failed(nightly.AUTO, {"a": "success", "b": "skipped"}))

    def test_auto_judges_no_night_without_results(self):
        for results in (None, {}):
            with self.subTest(results=results), self.assertRaises(SystemExit):
                nightly.is_failed(nightly.AUTO, results)


class Commands(unittest.TestCase):
    def test_one_command_for_each_verb(self):
        self.assertEqual(nightly.command_of(nightly.Action(nightly.OPEN, None, "b"), REPO, CHECKS),
                         ["gh", "issue", "create", "--repo", REPO, "--title", CHECKS.title, "--body", "b"])
        self.assertEqual(nightly.command_of(nightly.Action(nightly.COMMENT, 12, "b"), REPO, CHECKS),
                         ["gh", "issue", "comment", "12", "--repo", REPO, "--body", "b"])
        self.assertEqual(nightly.command_of(nightly.Action(nightly.CLOSE, 12, "b"), REPO, CHECKS),
                         ["gh", "issue", "close", "12", "--repo", REPO, "--comment", "b"])

    def test_an_action_is_described_by_its_issue(self):
        self.assertEqual(nightly.describe(nightly.Action(nightly.OPEN)), "open a new issue")
        self.assertEqual(nightly.describe(nightly.Action(nightly.COMMENT, 12)), "comment on #12")
        self.assertEqual(nightly.describe(nightly.Action(nightly.CLOSE, 12)), "close #12")

    def test_a_word_with_no_line_break_is_quoted_for_any_shell(self):
        self.assertEqual(nightly.shell_word("plain"), "plain")
        self.assertEqual(nightly.shell_word("two words"), "'two words'")

    def test_a_dry_run_is_one_line_for_each_command(self):
        commands = [["gh", "issue", "comment", "1", "--body", "a\nb"], ["gh", "issue", "close", "2", "--comment", "c"]]
        self.assertEqual(len(nightly.dry_run_lines(commands)), 2)
        self.assertTrue(all("\n" not in line for line in nightly.dry_run_lines(commands)))


def words_read_by_bash(line):
    """The words that bash reads from the command line `line`, by printing each of them to a stream split at NUL."""
    out = subprocess.run(["bash", "-c", 'eval "set -- $1"; printf "%s\\0" "$@"', "bash", line],
                         capture_output=True, text=True, check=True).stdout
    return out.split("\0")[:-1]


@unittest.skipUnless(shutil.which("bash"), "bash reads the commands that a dry run prints")
class ShellRoundTrip(unittest.TestCase):
    def test_a_shell_reads_each_dry_run_line_as_the_command_it_stands_for(self):
        body = "line one: 'quoted', \"double\", $HOME, `tick`, back\\slash\n\nline three <!-- x -->"
        commands = [["gh", "issue", "create", "--repo", REPO, "--title", "T: a 'b'", "--body", body],
                    ["gh", "issue", "close", "3", "--repo", REPO, "--comment", "no break here"]]
        for command, line in zip(commands, nightly.dry_run_lines(commands)):
            self.assertEqual(words_read_by_bash(line), command)


class Main(unittest.TestCase):
    def setUp(self):
        self.dir = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.dir)

    def write(self, name, text):
        path = self.dir / name
        path.write_text(text)
        return str(path)

    def call(self, *args, issues=(), dry_run=True):
        """Runs main with the issue list given as a file: the standard output, the standard error, and `run`'s calls."""
        listing = self.write("issues.json", json.dumps(list(issues)))
        argv = [*args, "--repo", REPO, "--run-url", RUN_URL, "--date", DATE, "--issues", listing]
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err), \
                mock.patch.object(nightly, "run") as run:
            status = nightly.main(argv + (["--dry-run"] if dry_run else []))
        self.assertEqual(status, 0)
        return out.getvalue(), err.getvalue(), run.call_args_list

    def test_a_dry_run_prints_the_comment_and_runs_nothing(self):
        needs = json.dumps({"host": {"result": "success"}, "web-browser": {"result": "failure"}})
        out, _, ran = self.call("checks", "failed", "--needs", needs, issues=[issue(57, CHECKS)])
        self.assertEqual(ran, [])
        self.assertEqual(out.count("\n"), 1)
        self.assertTrue(out.startswith("gh issue comment 57 --repo owner/name --body "))
        self.assertIn("Failed: web-browser", out)

    @unittest.skipUnless(shutil.which("bash"), "bash reads the commands that a dry run prints")
    def test_the_printed_command_is_the_one_a_real_run_would_run(self):
        needs = json.dumps({"web": {"result": "failure"}})
        out, _, _ = self.call("checks", "failed", "--needs", needs)
        _, _, ran = self.call("checks", "failed", "--needs", needs, dry_run=False)
        self.assertEqual(words_read_by_bash(out.strip()), ran[0].args[0])

    def test_a_real_run_carries_out_each_command(self):
        _, err, ran = self.call("checks", "clean", issues=[issue(3, CHECKS), issue(9, CHECKS)], dry_run=False)
        passed = nightly.night_comment(False, DATE, RUN_URL, None)
        self.assertEqual([call.args[0] for call in ran],
                         [nightly.command_of(nightly.Action(nightly.CLOSE, number, passed), REPO, CHECKS) for number in (3, 9)])
        self.assertIn("close #3", err)

    def test_a_failed_night_with_no_open_issue_opens_one_with_the_text_in_its_body_only(self):
        text = self.write("text.txt", "How to triage.\n")
        out, _, _ = self.call("checks", "failed", "--text", text)
        self.assertTrue(out.startswith("gh issue create --repo owner/name --title 'Nightly checks: what fails on main' --body "))
        self.assertIn("How to triage.", out)
        out, _, _ = self.call("checks", "failed", "--text", text, issues=[issue(4, CHECKS)])
        self.assertNotIn("How to triage.", out)

    def test_a_clean_night_with_no_open_issue_prints_nothing_to_run(self):
        out, err, ran = self.call("checks", "clean", issues=[issue(4, MUTATION)])
        self.assertEqual((out, ran), ("", []))
        self.assertIn("nothing to do", err)

    def test_the_command_line_judges_no_record(self):
        with self.assertRaises(SystemExit):
            self.call("mutation", "clean", issues=[issue(4, MUTATION)])

    def test_auto_closes_the_issue_when_no_job_failed(self):
        needs = json.dumps({"host": {"result": "success"}, "web": {"result": "skipped"}})
        out, _, _ = self.call("checks", "auto", "--needs", needs, issues=[issue(57, CHECKS)])
        self.assertTrue(out.startswith("gh issue close 57 --repo owner/name --comment "))

    def test_auto_comments_when_a_job_failed(self):
        needs = json.dumps({"host": {"result": "cancelled"}})
        out, _, _ = self.call("checks", "auto", "--needs", needs, issues=[issue(57, CHECKS)])
        self.assertTrue(out.startswith("gh issue comment 57 "))

    def test_auto_with_no_usable_results_stops_before_it_does_anything(self):
        for needs in ([], ["--needs", "{}"], ["--needs", "{broken"]):
            with self.subTest(needs=needs), self.assertRaises(SystemExit) as stopped:
                self.call("checks", "auto", *needs, issues=[issue(57, CHECKS)], dry_run=False)
            self.assertIn("auto needs --needs", str(stopped.exception))

    def test_a_failed_night_with_broken_needs_still_comments(self):
        out, _, _ = self.call("checks", "failed", "--needs", "{broken", issues=[issue(57, CHECKS)])
        self.assertNotIn("Failed:", out)
        self.assertTrue(out.startswith("gh issue comment 57 "))

    def test_the_date_defaults_to_today_in_utc(self):
        listing = self.write("issues.json", "[]")
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(io.StringIO()):
            nightly.main(["checks", "failed", "--repo", REPO, "--run-url", RUN_URL, "--issues", listing, "--dry-run"])
        self.assertIn(nightly.today().isoformat(), out.getvalue())

    def test_a_bad_date_is_refused(self):
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            nightly.main(["checks", "failed", "--repo", REPO, "--run-url", RUN_URL, "--date", "yesterday"])


class Gh(unittest.TestCase):
    def test_the_issues_come_from_gh_with_the_limit_and_the_fields_the_tool_reads(self):
        done = subprocess.CompletedProcess([], 0, stdout='[{"number": 3, "body": "b"}]')
        with mock.patch.object(nightly.subprocess, "run", return_value=done) as run:
            self.assertEqual(nightly.load_issues(REPO, None), [{"number": 3, "body": "b"}])
        command = run.call_args.args[0]
        self.assertEqual(command[:nightly.COMMAND_WORDS], ["gh", "issue", "list"])
        self.assertIn("--state", command)
        self.assertEqual(command[command.index("--state") + 1], "open")
        self.assertEqual(command[command.index("--limit") + 1], str(nightly.ISSUE_LIMIT))
        self.assertEqual(command[command.index("--json") + 1], "number,body")

    def test_a_failing_gh_ends_the_tool_with_a_message_that_leaves_the_body_out(self):
        failure = subprocess.CalledProcessError(1, ["gh"], stderr="HTTP 403")
        with mock.patch.object(nightly.subprocess, "run", side_effect=failure):
            with self.assertRaises(SystemExit) as stopped:
                nightly.run(["gh", "issue", "comment", "1", "--body", "secret body"])
        self.assertIn("HTTP 403", str(stopped.exception))
        self.assertNotIn("secret body", str(stopped.exception))

    def test_a_write_that_fails_without_stderr_names_the_status_and_leaves_the_body_out(self):
        argv = ["gh", "issue", "comment", "1", "--body", "secret body"]
        with mock.patch.object(nightly.subprocess, "run", side_effect=subprocess.CalledProcessError(4, argv)):
            with self.assertRaises(SystemExit) as stopped:
                nightly.run(argv)
        self.assertEqual(str(stopped.exception), "nightly_issue: gh issue comment failed: exit status 4")

    def test_a_missing_gh_ends_the_tool_with_a_message(self):
        with mock.patch.object(nightly.subprocess, "run", side_effect=FileNotFoundError("gh")):
            with self.assertRaises(SystemExit):
                nightly.run(["gh", "issue", "list"])


if __name__ == "__main__":
    unittest.main()
