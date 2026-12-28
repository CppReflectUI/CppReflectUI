#!/usr/bin/env python3
"""Tests of tools/features.py on a small invented shop."""
import contextlib
import io
import json
import pathlib
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import features as tool  # noqa: E402
import test_scenario_report as schemas  # noqa: E402 - its reader of the JSON Schema keywords we use

ROOT = pathlib.Path(__file__).parent.parent

SHOP = {
    "format": "cppreflectui.features", "version": 1,
    "features": [
        {"id": "basket", "title": "The basket", "tells": "What the buyer has chosen.", "cases": [
            {"id": "basket.add", "kind": "use", "says": "A tap adds a thing", "scenarios": ["sale", "fast_sale"]},
            {"id": "basket.empty", "kind": "edge", "says": "An empty basket says so", "scenarios": ["nothing"]},
            {"id": "basket.smell", "kind": "edge", "says": "It smells of apples", "scenarios": [],
             "unverified": "needs a nose"}]},
        {"id": "till", "title": "The till", "tells": "Where the buyer pays.", "cases": [
            {"id": "till.hurry", "kind": "edge", "says": "A sale in a hurry", "scenarios": ["fast_sale"]}]}],
    "scenarios": [
        {"name": "sale", "title": "A sale", "verifies": ["basket.add"], "board": True},
        {"name": "nothing", "title": "Nothing chosen", "verifies": ["basket.empty"], "board": True},
        {"name": "fast_sale", "title": "A sale in a hurry", "verifies": ["basket.add", "till.hurry"], "board": False,
         "why": "faster than a till's frame"}],
}


def run(place, verdicts, started="2026-01-02T00:00:00Z", commit="abc", changed_files=False, way=""):
    return {"format": "cppreflectui.run", "version": 1, "commit": commit, "changed_files": changed_files,
            "place": place, "started": started,
            "scenarios": [{"name": name, "title": name, "way": way, "verdict": verdict, "held": 1, "failed": 0}
                          for name, verdict in verdicts.items()]}


def states(rows, side):
    return {case["id"]: case[side]["state"] for row in rows for case in row["cases"]}


class Joined(unittest.TestCase):
    def test_a_case_without_a_run_is_not_run_and_one_that_says_why_is_left_out(self):
        rows = tool.joined(SHOP, [])
        self.assertEqual(states(rows, "desk"), {"basket.add": "not run", "basket.empty": "not run",
                                                "basket.smell": "left out", "till.hurry": "not run"})
        self.assertEqual(rows[0]["cases"][2]["desk"]["why"], "needs a nose")

    def test_a_case_whose_scenarios_all_stay_on_the_desk_is_left_out_on_a_board_with_their_reason(self):
        hurry = tool.joined(SHOP, [])[1]["cases"][0]
        self.assertEqual(hurry["board"], {"state": "left out", "why": "faster than a till's frame"})

    def test_a_case_is_proved_when_every_scenario_that_runs_there_passed(self):
        desk = run("desk", {"sale": "passed", "nothing": "passed"})
        board = run("till_board", {"sale": "passed", "nothing": "failed"})
        rows = tool.joined(SHOP, [desk, board])
        self.assertEqual(states(rows, "desk")["basket.add"], "not run")  # fast_sale has no run on the desk
        self.assertEqual(states(rows, "desk")["basket.empty"], "proved")
        self.assertEqual(states(rows, "board")["basket.add"], "proved")  # fast_sale does not run on a board
        self.assertEqual(states(rows, "board")["basket.empty"], "failed")

    def test_the_newest_run_of_a_scenario_counts_whatever_the_order_of_the_files(self):
        old = run("desk", {"nothing": "failed"}, started="2026-01-01T00:00:00Z")
        new = run("desk", {"nothing": "passed"}, started="2026-01-03T00:00:00Z")
        for runs in ([old, new], [new, old]):
            self.assertEqual(states(tool.joined(SHOP, runs), "desk")["basket.empty"], "proved")

    def test_a_scenario_that_did_not_end_is_told_from_one_that_failed(self):
        rows = tool.joined(SHOP, [run("desk", {"nothing": "no result"})])
        self.assertEqual(states(rows, "desk")["basket.empty"], "did not end")

    def test_a_skipped_scenario_and_another_way_are_no_proof(self):
        skipped = run("till_board", {"nothing": "skipped"})
        slow = run("desk", {"nothing": "passed"}, way="at a device frame")
        rows = tool.joined(SHOP, [skipped, slow])
        self.assertEqual(states(rows, "board")["basket.empty"], "not run")
        self.assertEqual(states(rows, "desk")["basket.empty"], "not run")

    def test_with_a_repository_a_proof_needs_a_clean_run_and_no_change_since(self):
        runs = [run("desk", {"nothing": "passed"}, commit="old")]
        self.assertEqual(states(tool.joined(SHOP, runs, lambda commit: commit == "old"), "desk")["basket.empty"],
                         "proved before")
        self.assertEqual(states(tool.joined(SHOP, runs, lambda commit: False), "desk")["basket.empty"], "proved")
        unclean = [run("desk", {"nothing": "passed"}, changed_files=True)]
        self.assertEqual(states(tool.joined(SHOP, unclean, lambda commit: False), "desk")["basket.empty"],
                         "passed with changed files")
        unknown = [run("desk", {"nothing": "passed"}, commit="")]
        self.assertEqual(states(tool.joined(SHOP, unknown, lambda commit: False), "desk")["basket.empty"],
                         "passed with changed files")

    def test_a_scenario_of_a_run_may_carry_its_own_commit(self):
        mixed = run("desk", {"nothing": "passed"}, commit="old")
        mixed["scenarios"][0]["commit"] = "new"
        rows = tool.joined(SHOP, [mixed], lambda commit: commit == "old")
        self.assertEqual(states(rows, "desk")["basket.empty"], "proved")


class Tool(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.dir = pathlib.Path(self.folder.name)
        self.features = self.dir / "features.json"
        self.features.write_text(json.dumps(SHOP))
        (self.dir / "runs" / "deep").mkdir(parents=True)
        (self.dir / "runs" / "deep" / "board.json").write_text(json.dumps(run("till_board", {"sale": "passed"})))
        (self.dir / "runs" / "other.json").write_text('{"format": "something else"}')
        (self.dir / "runs" / "broken.json").write_text("{")

    def run_tool(self, *given):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            try:
                status = tool.main([*given])
            except SystemExit as stop:
                status = stop.code
        return status, out.getvalue(), err.getvalue()

    def test_list_counts_the_states_of_each_feature_and_of_all(self):
        status, out, _ = self.run_tool("list", str(self.features), "--runs", str(self.dir / "runs"))
        self.assertEqual(status, 0)
        self.assertIn("basket: The basket (3 cases)\n  desk: 2 not run, 1 left out\n"
                      "  board: 1 not run, 1 proved, 1 left out", out)
        self.assertTrue(out.endswith("all 4 cases\n  desk: 3 not run, 1 left out\n"
                                     "  board: 1 not run, 1 proved, 2 left out\n"))

    def test_show_says_each_case_its_scenarios_and_why_it_is_left_out(self):
        status, out, _ = self.run_tool("show", str(self.features), "till")
        self.assertEqual(status, 0)
        self.assertEqual(out, "till: The till\n  till.hurry (edge case): A sale in a hurry\n"
                              "    verified by: fast_sale\n    desk: not run\n"
                              "    board: left out (faster than a till's frame)\n")
        self.assertIn("verified by: no scenario", self.run_tool("show", str(self.features), "basket")[1])

    def test_show_names_the_features_when_it_is_asked_for_none_of_them(self):
        status, _, _ = self.run_tool("show", str(self.features), "cellar")
        self.assertEqual(status, "features.py: there is no feature cellar. The features are: basket, till")

    def test_missing_lists_what_is_not_proved_and_ends_with_one(self):
        status, out, _ = self.run_tool("missing", str(self.features), "--board", "--runs", str(self.dir / "runs"))
        self.assertEqual(status, 1)
        self.assertEqual(out, "basket.empty: not run (nothing)\n1 cases are not proved on the board\n")

    def test_missing_ends_with_zero_when_everything_is_proved_or_left_out(self):
        whole = self.dir / "whole.json"
        whole.write_text(json.dumps(run("till_board", {"sale": "passed", "nothing": "passed"})))
        status, out, _ = self.run_tool("missing", str(self.features), "--board", "--runs", str(whole))
        self.assertEqual((status, out), (0, "every case is proved on the board or says why it is left out\n"))

    def test_json_prints_the_joined_lists(self):
        status, out, _ = self.run_tool("list", str(self.features), "--json")
        self.assertEqual(status, 0)
        self.assertEqual(json.loads(out)[1]["cases"][0]["board"]["state"], "left out")
        status, out, _ = self.run_tool("missing", str(self.features), "--desk", "--json")
        self.assertEqual([case["id"] for case in json.loads(out)], ["basket.add", "basket.empty", "till.hurry"])

    def test_a_file_of_another_format_named_as_a_run_is_refused(self):
        status, _, _ = self.run_tool("list", str(self.features), "--runs", str(self.dir / "runs" / "other.json"))
        self.assertIn("is no document of the format cppreflectui.run, version 1", status)
        status, _, _ = self.run_tool("list", str(self.dir / "runs" / "broken.json"))
        self.assertIn("cannot be read", status)

    def test_show_needs_a_feature_and_missing_a_side(self):
        self.assertEqual(self.run_tool("show", str(self.features))[0], 2)
        self.assertEqual(self.run_tool("missing", str(self.features))[0], 2)

    def test_a_repository_is_asked_for_changes_under_the_paths(self):
        # A tree of its own: the checkout of the tests may be one git refuses to read, as in a container.
        tree = self.dir / "tree"
        (tree / "kept").mkdir(parents=True)

        def git(*words):
            return subprocess.run(["git", "-C", str(tree), "-c", "user.name=test", "-c",
                                   "user.email=test@example.invalid", "-c", "commit.gpgsign=false", *words],
                                  check=True, capture_output=True, text=True).stdout.strip()
        git("init", "-q")
        for name in ("kept/file", "other"):
            (tree / name).write_text("first\n", encoding="utf-8")
        git("add", ".")
        git("commit", "-q", "-m", "first")
        first = git("rev-parse", "HEAD")
        (tree / "other").write_text("second\n", encoding="utf-8")
        git("commit", "-q", "-a", "-m", "second")
        self.assertFalse(tool.changed_since(str(tree), ["kept"])(first))  # nothing under the path moved
        self.assertTrue(tool.changed_since(str(tree), ["other"])(first))
        self.assertTrue(tool.changed_since(str(tree), ["."])(first))
        self.assertFalse(tool.changed_since(str(tree), ["."])(git("rev-parse", "HEAD")))
        unknown = "0123456789abcdef0123456789abcdef01234567"
        self.assertTrue(tool.changed_since(str(tree), ["."])(unknown))  # git does not know it: no proof

    def test_what_is_no_object_name_never_reaches_git(self):
        changed = tool.changed_since("/no/such/tree", ["."])
        for commit in ("--output=/tmp/x", "-h", "HEAD", "abc", "abcdefg; ls", ""):
            self.assertTrue(changed(commit))
        self.assertTrue(tool.OBJECT_NAME.fullmatch("c8c88ab4"))


class Watch(unittest.TestCase):
    FILE = ROOT / "examples" / "watch" / "features.json"

    def test_the_watchs_file_is_read_and_every_case_has_a_state(self):
        rows = tool.joined(tool.document(self.FILE, tool.FEATURES_FORMAT), [])
        self.assertGreater(len(rows), 1)
        self.assertLessEqual({case["desk"]["state"] for row in rows for case in row["cases"]}, {"not run", "left out"})

    def test_the_watchs_file_and_the_shop_have_the_form_of_the_schema(self):
        schema = json.loads((ROOT / "docs" / "reference" / "features.schema.json").read_text())
        self.assertEqual(schemas.faults(json.loads(self.FILE.read_text()), schema), [])
        self.assertEqual(schemas.faults(SHOP, schema), [])
        self.assertNotEqual(schemas.faults({**SHOP, "scenarios": [{"name": "sale"}]}, schema), [])

    def test_every_case_and_scenario_of_the_watch_names_the_other(self):
        read = json.loads(self.FILE.read_text())
        by = {case["id"]: set(case["scenarios"]) for feature in read["features"] for case in feature["cases"]}
        for scenario in read["scenarios"]:
            for case in scenario["verifies"]:
                self.assertIn(scenario["name"], by[case])
        verified = {(name, case) for case, names in by.items() for name in names}
        self.assertEqual(verified, {(one["name"], case) for one in read["scenarios"] for case in one["verifies"]})


if __name__ == "__main__":
    unittest.main()
