#!/usr/bin/env python3
"""Tests of tools/hand_checks.py, and of what tools/features.py makes of its records, on a small invented shop."""
import contextlib
import hashlib
import io
import json
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import features as proof  # noqa: E402
import hand_checks as tool  # noqa: E402
import test_features as shop  # noqa: E402 - the shop and its runs
import test_scenario_report as schemas  # noqa: E402 - its reader of the JSON Schema keywords we use

ROOT = pathlib.Path(__file__).parent.parent
PHOTO = b"a photo of the till"
FIRMWARE = b"the till's program"


def check(case="till.hurry", date="2026-01-05", commit="abc1234", by="person"):
    return {"case": case, "date": date, "by": by, "commit": commit,
            "image": {"name": "till.bin", "sha256": hashlib.sha256(FIRMWARE).hexdigest()},
            "evidence": {"kind": "camera", "sha256": hashlib.sha256(PHOTO).hexdigest()}}


def hands(*checks):
    return {"format": "cppreflectui.hand-checks", "version": 1, "place": "till_board", "checks": list(checks)}


def board(rows):
    return {case["id"]: case["board"] for row in rows for case in row["cases"]}


class Joined(unittest.TestCase):
    def test_a_case_left_out_on_a_board_with_a_check_is_checked_by_hand_and_keeps_its_reason(self):
        hurry = board(proof.joined(shop.SHOP, [], hands=[hands(check())]))["till.hurry"]
        self.assertEqual(hurry, {"state": "checked by hand", "why": "faster than a till's frame",
                                 "hand": {"date": "2026-01-05", "by": "person"}})

    def test_a_check_changes_nothing_on_the_desk_and_nothing_of_a_case_a_scenario_proves(self):
        rows = proof.joined(shop.SHOP, [], hands=[hands(check(), check("basket.empty"))])
        self.assertEqual(rows[1]["cases"][0]["desk"]["state"], "not run")
        self.assertEqual(board(rows)["basket.empty"], {"state": "not run"})

    def test_the_newest_check_of_a_case_counts_whatever_the_order(self):
        old, new = check(date="2026-01-05", by="person"), check(date="2026-01-09", by="agent")
        for checks in ([old, new], [new, old]):
            hurry = board(proof.joined(shop.SHOP, [], hands=[hands(*checks)]))["till.hurry"]
            self.assertEqual(hurry["hand"], {"date": "2026-01-09", "by": "agent"})

    def test_with_a_repository_a_check_counts_until_the_program_changes(self):
        same = proof.joined(shop.SHOP, [], lambda commit: False, [hands(check())])
        moved = proof.joined(shop.SHOP, [], lambda commit: commit == "abc1234", [hands(check())])
        self.assertEqual(board(same)["till.hurry"]["state"], "checked by hand")
        self.assertEqual(board(moved)["till.hurry"]["state"], "proved before")
        self.assertEqual(board(moved)["till.hurry"]["hand"]["date"], "2026-01-05")

    def test_the_sums_count_what_was_checked_by_hand(self):
        rows = proof.joined(shop.SHOP, [], hands=[hands(check())])
        self.assertIn("board: 2 not run, 1 checked by hand, 1 left out", proof.listed(rows))


class Tool(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.dir = pathlib.Path(self.folder.name)
        self.features = self.dir / "features.json"
        self.features.write_text(json.dumps(shop.SHOP))
        self.checks = self.dir / "proof" / "hands.json"
        self.checks.parent.mkdir()
        self.photo = self.dir / "photo.jpg"
        self.photo.write_bytes(PHOTO)
        self.firmware = self.dir / "till.bin"
        self.firmware.write_bytes(FIRMWARE)

    def said(self, *given):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = tool.main([str(one) for one in given])
        return code, out.getvalue()

    def refused(self, *given):
        with self.assertRaises(SystemExit) as stopped, contextlib.redirect_stderr(io.StringIO()):
            tool.main([str(one) for one in given])
        return str(stopped.exception.code)

    def record(self, case="till.hurry", *more):
        return self.said("record", self.features, self.checks, case, "--kind", "camera", "--evidence", self.photo,
                         "--image", self.firmware, "--place", "till_board", "--date", "2026-01-05", *more)

    def test_the_list_names_each_case_no_scenario_proves_on_a_board_with_its_reason_and_what_to_follow(self):
        code, text = self.said("list", self.features)
        self.assertEqual(code, 0)
        self.assertIn("2 cases have no scenario that runs on a board; 0 have a check on record.", text)
        self.assertIn("- [ ] `till.hurry`: A sale in a hurry", text)
        self.assertIn("  - Why no scenario proves it on a board: faster than a till's frame", text)
        self.assertIn("  - Follow by hand: A sale in a hurry (`fast_sale`)", text)
        self.assertIn("- [ ] `basket.smell`: It smells of apples", text)
        self.assertIn("  - Why no scenario proves it on a board: needs a nose", text)
        self.assertNotIn("basket.add", text)
        self.assertEqual(text.count("not checked yet"), 2)

    def test_a_recorded_check_ticks_its_case_and_the_features_tool_counts_it(self):
        code, text = self.record("till.hurry", "--by", "agent", "--commit", "abc1234", "--note", "The till rang.")
        self.assertEqual((code, text.strip()), (0, f"till.hurry: recorded in {self.checks}"))
        code, text = self.said("list", self.features, "--runs", self.checks.parent)
        self.assertIn("- [x] `till.hurry`", text)
        self.assertIn("  - checked 2026-01-05 by agent", text)
        self.assertIn("2 cases have no scenario that runs on a board; 1 have a check on record.", text)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            proof.main(["list", str(self.features), "--runs", str(self.checks.parent)])
        self.assertIn("1 checked by hand", out.getvalue())

    def test_the_document_names_hashes_and_the_firmware_but_no_path_of_the_evidence(self):
        self.record("till.hurry", "--note", "The till rang.")
        written = json.loads(self.checks.read_text())
        self.assertEqual(written["checks"], [{**check(commit=""), "note": "The till rang."}])
        self.assertEqual(written["place"], "till_board")
        self.assertNotIn("photo", self.checks.read_text())
        self.assertNotIn(str(self.dir), self.checks.read_text())
        schema = json.loads((ROOT / "docs" / "reference" / "hand-checks.schema.json").read_text())
        self.assertEqual(schemas.faults(written, schema), [])
        by_smell = hands({**check(), "evidence": {"kind": "smell", "sha256": "0"}})
        self.assertNotEqual(schemas.faults(by_smell, schema), [])

    def test_a_second_check_is_added_to_the_document(self):
        self.record("till.hurry")
        self.said("record", self.features, self.checks, "basket.smell", "--kind", "console", "--evidence", self.photo,
                  "--image", self.firmware)
        cases = [one["case"] for one in json.loads(self.checks.read_text())["checks"]]
        self.assertEqual(cases, ["till.hurry", "basket.smell"])

    def test_the_day_is_today_when_none_is_given(self):
        self.said("record", self.features, self.checks, "till.hurry", "--kind", "camera", "--evidence", self.photo,
                  "--image", self.firmware, "--place", "till_board")
        self.assertRegex(json.loads(self.checks.read_text())["checks"][0]["date"], r"^\d{4}-\d{2}-\d{2}$")

    def test_open_ends_with_one_until_every_case_has_a_check_that_counts(self):
        self.assertEqual(self.said("list", self.features, "--open")[0], 1)
        self.record("till.hurry")
        self.assertEqual(self.said("list", self.features, "--runs", self.checks, "--open")[0], 1)
        self.record("basket.smell")
        self.assertEqual(self.said("list", self.features, "--runs", self.checks, "--open")[0], 0)
        self.assertEqual(self.said("list", self.features, "--open")[0], 1)

    def test_a_check_of_a_changed_program_is_asked_for_again(self):
        rows = proof.joined(shop.SHOP, [], lambda commit: True, [hands(check())])
        text = tool.listed(tool.by_hand_cases(rows), {})
        self.assertIn("- [ ] `till.hurry`", text)
        self.assertIn("checked 2026-01-05 by person, and the program changed since: check it again", text)

    def test_json_prints_the_cases(self):
        self.record("till.hurry")
        cases = json.loads(self.said("list", self.features, "--runs", self.checks, "--json")[1])
        self.assertEqual([(case["id"], case["board"]["state"]) for case in cases],
                         [("basket.smell", "left out"), ("till.hurry", "checked by hand")])

    def test_nothing_is_left_for_a_hand_when_every_case_has_a_scenario_on_a_board(self):
        basket = shop.SHOP["features"][0]
        whole = {**shop.SHOP, "features": [{**basket, "cases": basket["cases"][:2]}]}
        self.features.write_text(json.dumps(whole))
        code, text = self.said("list", self.features, "--open")
        self.assertEqual((code, text.strip()),
                         (0, "Every case is proved on a board by a scenario: nothing is left for a hand."))

    def test_a_case_that_a_scenario_proves_on_a_board_is_refused(self):
        self.assertIn("basket.add has a scenario that runs on a board (sale, fast_sale)", self.refused(
            "record", self.features, self.checks, "basket.add", "--kind", "camera", "--evidence", self.photo,
            "--image", self.firmware, "--place", "till_board"))
        self.assertFalse(self.checks.exists())

    def test_an_unknown_case_a_missing_file_and_a_new_document_without_a_board_are_refused(self):
        self.assertIn("there is no case till.sings", self.refused(
            "record", self.features, self.checks, "till.sings", "--kind", "camera", "--evidence", self.photo,
            "--image", self.firmware, "--place", "till_board"))
        self.assertIn("cannot be read", self.refused(
            "record", self.features, self.checks, "till.hurry", "--kind", "camera", "--evidence", self.dir / "none.jpg",
            "--image", self.firmware, "--place", "till_board"))
        self.assertIn("name the board it is for with --place", self.refused(
            "record", self.features, self.checks, "till.hurry", "--kind", "camera", "--evidence", self.photo,
            "--image", self.firmware))
        self.assertFalse(self.checks.exists())

    def test_verify_says_which_check_a_file_is_the_evidence_of(self):
        self.record("till.hurry")
        code, text = self.said("verify", self.checks, self.photo)
        self.assertEqual((code, text.strip()), (0, f"{self.photo}: the evidence of till.hurry (2026-01-05)"))
        code, text = self.said("verify", self.checks, self.photo, self.firmware)
        self.assertEqual(code, 1)
        self.assertIn(f"{self.firmware}: the evidence of no check", text)

    def test_a_document_of_hand_checks_named_as_a_run_is_read_as_what_it_is(self):
        self.record("till.hurry")
        self.assertEqual(proof.run_files([self.checks]), [])
        self.assertEqual(proof.hand_files([self.checks, self.features]), [self.checks])
        self.assertEqual(proof.hand_files([self.checks.parent]), [self.checks])


class Watch(unittest.TestCase):
    FILE = ROOT / "examples" / "watch" / "features.json"

    def test_the_watchs_cases_for_a_hand_are_the_ones_its_board_runs_leave_out(self):
        features = json.loads(self.FILE.read_text())
        cases = tool.by_hand_cases(proof.joined(features, []))
        self.assertTrue(cases)
        for case in cases:
            self.assertEqual(case["board"]["state"], "left out")
            self.assertTrue(case["board"]["why"])


if __name__ == "__main__":
    unittest.main()
