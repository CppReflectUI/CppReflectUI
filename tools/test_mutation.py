#!/usr/bin/env python3
"""Unit tests of the nightly parts of tools/mutation.py, tools/mutation_plan.py and
tools/mutation_summary.py: python3 tools/test_mutation.py"""

import json
import pathlib
import re
import subprocess
import sys
import tempfile
import unittest

TOOLS = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))

import mutation  # noqa: E402
import mutation_accepted as accepted_file  # noqa: E402
import mutation_mapping as mapping  # noqa: E402
import mutation_plan as plan  # noqa: E402
import mutation_summary as summary  # noqa: E402

CONFIG = {"default": {"tests": ".", "targets": None},
          "headers": {"include/crui/a.hpp": {"tests": "^a$", "targets": "a"}}}


def git(root, *args):
    subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", *args], cwd=root, check=True,
                   capture_output=True)


def repository():
    """A repository with two commits: the second changes a.hpp, adds detail/b.hpp, deletes c.hpp."""
    root = pathlib.Path(tempfile.mkdtemp())
    (root / "include/crui/detail").mkdir(parents=True)
    (root / "include/crui/a.hpp").write_text("1\n")
    (root / "include/crui/c.hpp").write_text("1\n")
    (root / "include/crui/data.json").write_text("1\n")
    git(root, "init", "-q")
    git(root, "add", ".")
    git(root, "commit", "-qm", "base")
    (root / "include/crui/a.hpp").write_text("2\n")
    (root / "include/crui/detail/b.hpp").write_text("1\n")
    (root / "include/crui/data.json").write_text("2\n")
    (root / "include/crui/c.hpp").unlink()
    git(root, "add", "-A")
    git(root, "commit", "-qm", "change")
    return root


class Plan(unittest.TestCase):
    def test_lists_changed_headers_that_still_exist(self):
        root = repository()
        self.assertEqual(plan.changed_headers("HEAD~1", root), ["include/crui/a.hpp", "include/crui/detail/b.hpp"])

    def test_a_header_whose_name_could_be_read_as_a_command_ends_the_plan(self):
        root = repository()
        (root / "include/crui/x$(id).hpp").write_text("1\n")
        git(root, "add", "-A")
        git(root, "commit", "-qm", "odd name")
        with self.assertRaises(SystemExit) as stopped:
            plan.changed_headers("HEAD~1", root)
        self.assertIn("x$(id).hpp", str(stopped.exception))

    def test_nothing_changed_is_no_work(self):
        root = repository()
        result = plan.plan("HEAD", CONFIG, root)
        self.assertFalse(result["any"])
        self.assertEqual(result["matrix"], {"include": []})

    def test_a_listed_header_gets_its_tests_and_an_unlisted_one_the_default(self):
        root = repository()
        shards = plan.plan("HEAD~1", CONFIG, root)["matrix"]["include"]
        self.assertEqual(shards[0], {"name": "a", "header": "include/crui/a.hpp", "tests": "^a$", "targets": "a",
                                     "fallback": False, "logic": False, "part": "", "jobs": 2})
        self.assertEqual(shards[1], {"name": "detail-b", "header": "include/crui/detail/b.hpp", "tests": ".",
                                     "targets": "", "fallback": True, "logic": False, "part": "", "jobs": 2})

    def test_a_header_with_parts_is_one_shard_for_each_part_and_keeps_its_logic_flag(self):
        config = {"default": CONFIG["default"], "headers": {
            "include/crui/a.hpp": {"tests": "^a$", "targets": "a", "logic": True, "parts": 2}}}
        shards = plan.plan("HEAD~1", config, repository())["matrix"]["include"]
        self.assertEqual([(s["name"], s["part"], s["logic"]) for s in shards[:2]],
                         [("a-1of2", "1/2", True), ("a-2of2", "2/2", True)])
        self.assertEqual(len(shards), 3)  # and the unlisted detail/b.hpp

    def test_the_real_config_splits_the_slow_headers_and_runs_five_headers_logic_only(self):
        headers = json.loads(plan.CONFIG.read_text())["headers"]
        logic = sorted(h for h, c in headers.items() if c.get("logic"))
        self.assertEqual(logic, ["include/crui/look.hpp", "include/crui/one_of.hpp", "include/crui/style.hpp",
                                 "include/crui/tree.hpp", "include/crui/values.hpp"])
        self.assertEqual({h: c["parts"] for h, c in headers.items() if "parts" in c},
                         {"include/crui/look.hpp": 3, "include/crui/props.hpp": 3, "include/crui/tokens.hpp": 4,
                          "include/crui/shown.hpp": 3, "include/crui/detail/missing.hpp": 3})
        self.assertEqual({h: c["jobs"] for h, c in headers.items() if "jobs" in c}, {"include/crui/look.hpp": 1})

    def test_github_output_lines(self):
        root = repository()
        out = pathlib.Path(tempfile.mkdtemp()) / "out"
        plan.write_github_output(out, plan.plan("HEAD~1", CONFIG, root))
        lines = out.read_text().splitlines()
        self.assertEqual(lines[0], "any=true")
        self.assertEqual(lines[1], "since=HEAD~1")
        self.assertEqual(len(json.loads(lines[2].removeprefix("matrix="))["include"]), 2)

    def test_every_header_of_include_lv_has_its_own_tests_and_none_falls_back_to_all_tests(self):
        config = json.loads(plan.CONFIG.read_text())["headers"]
        headers = sorted(p.relative_to(plan.ROOT).as_posix() for p in (plan.ROOT / "include/crui").rglob("*.hpp"))
        self.assertEqual([h for h in headers if h not in config], [])

    def test_the_real_config_names_a_test_for_every_listed_header(self):
        config = json.loads(plan.CONFIG.read_text())
        for header, chosen in config["headers"].items():
            self.assertTrue((plan.ROOT / header).exists(), header)
            self.assertTrue(chosen["tests"] and chosen["targets"], header)


def registered_tests():
    """(ctest names, build targets) that tests/CMakeLists.txt registers, read from its text.
    A compile-fail test is the ctest `fail_<name>` and has no target of its own to build."""
    text = (plan.ROOT / "tests/CMakeLists.txt").read_text()
    targets = set(re.findall(r"^\s*(?:cppreflectui_test|add_executable)\((\w+)", text, re.M))
    names = set(targets) | set(re.findall(r"add_test\(NAME (\w+)", text))
    names |= {"fail_" + n for n in re.findall(r"^\s*cppreflectui_compile_fail(?:_message)?\((\w+)", text, re.M)}
    return names, targets


class MappingMatchesTheTests(unittest.TestCase):
    """A pattern that matches no test, or a target that does not exist, makes a shard of the
    nightly run stop on its baseline or judge a header by nothing (owned.hpp, tokens.hpp)."""

    def test_every_alternative_of_every_pattern_matches_a_registered_test(self):
        names, _ = registered_tests()
        config = json.loads(plan.CONFIG.read_text())
        for header, chosen in config["headers"].items():
            for alternative in chosen["tests"].split("|"):
                self.assertTrue(any(re.search(alternative, n) for n in names), f"{header}: {alternative}")

    def test_every_target_exists(self):
        _, targets = registered_tests()
        config = json.loads(plan.CONFIG.read_text())
        for header, chosen in config["headers"].items():
            for target in chosen["targets"].split():
                self.assertIn(target, targets, header)

    def test_a_test_that_includes_a_header_judges_its_mutants(self):
        # A mutant that only a test outside the list kills is reported as a survivor. The umbrella
        # headers name a few tests on purpose, a heavy test (ports, examples) costs too much for
        # each mutant, and no_default_theme exists only in the preset host-v96-no-theme.
        umbrella = {"include/crui/crui.hpp", "include/crui/all.hpp"}
        heavy = re.compile(r"^(ports_|example|large_tree|fuzz|no_default_theme$)|_printer$")
        _, targets = registered_tests()
        config = json.loads(plan.CONFIG.read_text())
        for header, chosen in config["headers"].items():
            if header in umbrella:
                continue
            include = "<" + header.removeprefix("include/") + ">"
            for target in sorted(t for t in targets if not heavy.search(t)):
                source = plan.ROOT / "tests" / f"{target}.cpp"
                if source.exists() and include in source.read_text(errors="replace"):
                    self.assertRegex(target, chosen["tests"], f"{header}: {target} includes it")

    def test_the_reader_finds_both_kinds_of_test(self):
        names, targets = registered_tests()
        self.assertTrue({"tokens", "fail_token_bad_color", "signal_tokens_check"} <= names)
        self.assertIn("tokens", targets)
        self.assertNotIn("fail_token_bad_color", targets)


class Accepted(unittest.TestCase):
    def test_a_mutant_is_matched_without_its_line_number(self):
        self.assertEqual(mutation.mutant_text("line 12: a == b  ->  a != b"), "a == b  ->  a != b")
        self.assertEqual(mutation.mutant_text("(a line was removed or added)"), "(a line was removed or added)")

    def test_only_the_accepted_rows_of_the_header_count(self):
        path = pathlib.Path(tempfile.mkdtemp()) / "accepted.json"
        path.write_text(json.dumps([{"header": "h1", "mutant": "x  ->  y", "reason": "equivalent"},
                                    {"header": "h2", "mutant": "p  ->  q", "reason": "arid"}]))
        self.assertEqual(mutation.accepted_for(str(path), "h1"), {"x  ->  y": "equivalent"})
        self.assertEqual(mutation.accepted_for(None, "h1"), {})
        self.assertEqual(mutation.accepted_for(str(path.with_name("none.json")), "h1"), {})


class AcceptedFile(unittest.TestCase):
    def test_every_triage_names_a_header_a_mutant_and_a_reason(self):
        rows = json.loads((plan.TOOLS / "mutation_accepted.json").read_text())
        for row in rows:
            self.assertTrue((plan.ROOT / row["header"]).exists(), row)
            self.assertIn("  ->  ", row["mutant"])
            self.assertTrue(row["reason"].strip(), row)

    def test_the_file_is_one_sorted_entry_per_line(self):
        path = plan.TOOLS / "mutation_accepted.json"
        rows = json.loads(path.read_text())
        self.assertEqual(path.read_text(), accepted_file.canonical(rows))

    def test_the_canonical_form_puts_each_entry_on_a_line_in_order(self):
        text = accepted_file.canonical([{"header": "b", "mutant": "1  ->  2", "reason": "r"},
                                        {"header": "a", "mutant": "3  ->  4", "reason": "r"}])
        self.assertEqual(text, '[\n  {"header": "a", "mutant": "3  ->  4", "reason": "r"},\n'
                               '  {"header": "b", "mutant": "1  ->  2", "reason": "r"}\n]\n')

    def test_the_triaged_mutant_of_runtime_hpp_is_matched_as_the_run_describes_it(self):
        accepted = mutation.accepted_for(str(plan.TOOLS / "mutation_accepted.json"), "include/crui/runtime.hpp")
        self.assertIn(mutation.mutant_text("line 507: }  ->  continue; }"), accepted)


class ChildLocale(unittest.TestCase):
    def test_a_command_runs_in_the_c_locale_so_that_gcc_writes_plain_quotes(self):
        code, output = mutation.run("echo $LC_ALL", cwd=".")
        self.assertEqual((code, output.strip()), (0, "C"))


class Baseline(unittest.TestCase):
    def test_a_failed_baseline_shows_the_verdict_and_the_end_of_the_output(self):
        output = "\n".join(f"line {n}" for n in range(mutation.BASELINE_TAIL_LINES + 10))
        text = mutation.baseline_failure("invalid", output)
        self.assertIn("do not pass on the unchanged header", text)
        self.assertIn("(invalid)", text)
        self.assertIn(f"line {mutation.BASELINE_TAIL_LINES + 9}", text)
        self.assertNotIn("line 9\n", text)

    def test_judge_with_output_says_which_step_decided(self):
        steps = iter([(1, "error: expected ';'"), (0, "built"), (1, "1 test failed")])
        old, mutation.run = mutation.run, lambda command, cwd=None: next(steps)
        try:
            self.assertEqual(mutation.judge_with_output("p", "t", None, 1), ("invalid", "error: expected ';'"))
            self.assertEqual(mutation.judge_with_output("p", "t", None, 1), ("killed", "1 test failed"))
        finally:
            mutation.run = old


class TrackFiles(unittest.TestCase):
    def test_the_copy_lists_its_files_to_git(self):
        with tempfile.TemporaryDirectory() as directory:
            tree = pathlib.Path(directory)
            (tree / "tokens.json").write_text("{}")
            mutation.track_files(tree)
            listed = subprocess.run(["git", "ls-files", "*.json"], cwd=tree, capture_output=True, text=True, check=True)
            self.assertEqual(listed.stdout.split(), ["tokens.json"])

    def test_a_second_run_sees_a_file_that_is_gone(self):
        with tempfile.TemporaryDirectory() as directory:
            tree = pathlib.Path(directory)
            (tree / "a.json").write_text("{}")
            mutation.track_files(tree)
            (tree / "a.json").unlink()
            mutation.track_files(tree)
            listed = subprocess.run(["git", "ls-files"], cwd=tree, capture_output=True, text=True, check=True)
            self.assertEqual(listed.stdout.split(), [])


class Decoding(unittest.TestCase):
    def test_a_byte_that_is_no_utf8_in_the_output_of_a_test_does_not_end_the_run(self):
        code, output = mutation.run("printf '\\216 end'", cwd=".")
        self.assertEqual(code, 0)
        self.assertTrue(output.endswith(" end"))


class Parts(unittest.TestCase):
    def test_the_parts_are_disjoint_and_cover_every_mutant(self):
        mutants = list(range(7))
        parts = [mutation.mutants_of_part(mutants, f"{k}/3") for k in (1, 2, 3)]
        self.assertEqual(sorted(m for part in parts for m in part), mutants)
        self.assertEqual(parts[0], [0, 3, 6])

    def test_a_part_out_of_range_stops_the_run(self):
        for bad in ("0/2", "3/2", "x/2", "1", "1/"):
            with self.assertRaises(SystemExit):
                mutation.mutants_of_part([1, 2], bad)


class GitInTheCopy(unittest.TestCase):
    def test_a_failure_of_git_stops_the_run_and_shows_what_git_printed(self):
        with tempfile.TemporaryDirectory() as directory:
            tree = pathlib.Path(directory)
            (tree / "a.json").write_text("{}")
            mutation.track_files(tree)
            (tree / ".git" / "index.lock").write_text("")  # a second git at work: add -A cannot go on
            with self.assertRaises(SystemExit) as stopped:
                mutation.track_files(tree)
            self.assertIn("index.lock", str(stopped.exception))
            self.assertIn("ended with 128", str(stopped.exception))

    def test_git_is_told_to_trust_the_directory(self):
        calls = []
        saved = mutation.subprocess.run
        mutation.subprocess.run = lambda command, **kw: calls.append(command) or subprocess.CompletedProcess(command, 0, "", "")
        try:
            mutation.git_in("somewhere", "status")
        finally:
            mutation.subprocess.run = saved
        self.assertEqual(calls, [["git", "-c", "safe.directory=*", "status"]])


class CommentMutants(unittest.TestCase):
    ORIGINAL = "int a = 1;\n  // a note\nint b = 2;\n"

    def mutants(self, directory, texts):
        out = []
        for i, text in enumerate(texts):
            path = pathlib.Path(directory, f"m{i}.hpp")
            path.write_text(text)
            out.append(path)
        return out

    def test_an_inserted_statement_is_described_in_front_of_the_line_it_precedes(self):
        with tempfile.TemporaryDirectory() as d:
            mutant = pathlib.Path(d) / "m.hpp"
            mutant.write_text("switch (c) {\n  break;\n  case 1:\n    go();\n}\n")
            self.assertEqual(mutation.describe("switch (c) {\n  case 1:\n    go();\n}\n", mutant),
                             "line 2: case 1:  ->  break; case 1:")
            mutant.write_text("a();\nc();\n")
            self.assertEqual(mutation.describe("a();\nb();\nc();\n", mutant), "line 2: b();  ->  ")
            mutant.write_text("a();\nB();\n")
            self.assertEqual(mutation.describe("a();\nb();\n", mutant), "line 2: b();  ->  B();")

    def test_a_jump_where_control_never_arrives_is_dropped_and_duplicates_are_judged_once(self):
        original = "switch (c) {\n  case 1:\n    go();\n    break;\n  default:\n    break;\n}\nfor (;;) {\n  step();\n}\n"
        lines = original.splitlines()
        variants = {
            "first in the switch": lines[:1] + ["break;"] + lines[1:],
            "after a break": lines[:4] + ["break;"] + lines[4:],
            "before the same break": lines[:5] + ["break;"] + lines[5:],
            "in the loop": lines[:8] + ["break;"] + lines[8:],
            "the same again": lines[:8] + ["break;"] + lines[8:],
            "before a call": lines[:2] + ["continue;"] + lines[2:],
        }
        with tempfile.TemporaryDirectory() as d:
            mutants = []
            for i, body in enumerate(variants.values()):
                m = pathlib.Path(d) / f"m{i}.hpp"
                m.write_text("\n".join(body) + "\n")
                mutants.append(m)
            kept = mutation.without_unjudgeable_mutants(mutants, original)
        self.assertEqual([m.name for m in kept], ["m3.hpp", "m5.hpp"])

    def test_a_mutant_of_a_comment_line_is_dropped_and_one_of_code_is_kept(self):
        with tempfile.TemporaryDirectory() as directory:
            comment = "int a = 1;\n  /*// a note*/\nint b = 2;\n"
            code = "int a = 1;\n  // a note\nint b = 3;\n"
            kept = mutation.without_unjudgeable_mutants(self.mutants(directory, [comment, code]), self.ORIGINAL)
            self.assertEqual([m.name for m in kept], ["m1.hpp"])

    def test_a_guard_is_dropped_and_a_static_assert_taken_out_is_judged(self):
        with tempfile.TemporaryDirectory() as directory:
            original = "#pragma once\nstatic_assert(sizeof(int) == 4);\nint b;\n"
            guard = original.replace("#pragma once", "/*#pragma once*/")
            gone = original.replace("static_assert(sizeof(int) == 4);", "/*static_assert(sizeof(int) == 4);*/")
            kept = mutation.without_unjudgeable_mutants(self.mutants(directory, [guard, gone]), original)
            self.assertEqual([m.name for m in kept], ["m1.hpp"])

    def test_a_trailing_comment_does_not_make_a_line_a_comment(self):
        with tempfile.TemporaryDirectory() as directory:
            original = "int a = 1;  // one\n"
            kept = mutation.without_unjudgeable_mutants(self.mutants(directory, ["int a = 2;  // one\n"]), original)
            self.assertEqual(len(kept), 1)


class Result(unittest.TestCase):
    def row(self, **kw):
        base = {"header": "include/crui/a.hpp", "since": "abc", "mutants": 10, "judged": 10, "complete": True,
                "killed": 9, "survived": 0, "accepted": 1, "invalid": 0, "survivors": []}
        return {**base, **kw}

    def test_exit_codes(self):
        self.assertEqual(mutation.exit_code(self.row()), 0)
        self.assertEqual(mutation.exit_code(self.row(survivors=["line 1: a  ->  b"])), 1)
        self.assertEqual(mutation.exit_code(self.row(complete=False, judged=4)), 2)
        self.assertEqual(mutation.exit_code(self.row(complete=False, survivors=["s"])), 1)

    def test_result_row_counts_accepted_survivors_apart(self):
        class Args:
            header = "h"
            since = "s"
        row = mutation.result_row(Args, {"killed": 5, "survived": 3, "invalid": 1}, ["one"], ["a", "b"], 9, 12)
        self.assertEqual((row["survived"], row["accepted"], row["complete"]), (1, 2, False))

    def test_summary_names_survivors_and_what_was_not_covered(self):
        text = summary.summary(self.row(complete=False, judged=4, survived=1, survivors=["line 3: a  ->  b"]))
        self.assertIn("1 survived", text)
        self.assertIn("4 of 10 mutants were judged; the rest were not reached", text)
        self.assertNotIn("no entry in tools/mutation_tests.json", text)
        self.assertIn("a.hpp has no entry in tools/mutation_tests.json",
                      summary.summary(self.row(), fallback=True))
        self.assertIn("line 3: a  ->  b", text)
        self.assertIn("mutation_accepted.json", text)
        self.assertNotIn("```", summary.summary(self.row()))

    def test_judge_all_stops_at_the_time_budget_and_puts_the_header_back(self):
        tree = pathlib.Path(tempfile.mkdtemp())
        (tree / "h.hpp").write_text("mutant")
        mutant = tree / "m.hpp"
        mutant.write_text("mutant")

        class Args:
            header = "h.hpp"
            time_budget = -1  # spent before the first mutant
            preset = "p"
            tests = "t"
            targets = None
            test_timeout = 1
        old, mutation.TREE = mutation.TREE, tree
        try:
            result = mutation.judge_all(Args, "original", [mutant], {})
        finally:
            mutation.TREE = old
        self.assertEqual(result, ({"killed": 0, "survived": 0, "invalid": 0}, [], []))
        self.assertEqual((tree / "h.hpp").read_text(), "original")


class MappingCallsItsHeader(unittest.TestCase):
    """Every test that judges a header includes it, directly or through others: else no mutant of the header can
    change what the test does (detail/png.hpp was judged by the tests of the decoder)."""

    def test_every_listed_test_includes_its_header(self):
        config = json.loads(plan.CONFIG.read_text())
        self.assertEqual(mapping.mistakes(config, plan.ROOT), [])

    def test_a_test_that_does_not_include_the_header_is_named(self):
        root = pathlib.Path(tempfile.mkdtemp())
        files = {"include/crui/a.hpp": "", "include/crui/b.hpp": '#include "a.hpp"\n', "tests/direct.cpp": "#include <crui/b.hpp>\n",
                 "tests/other.cpp": "// #include <crui/a.hpp>\n", "tests/fail/a_bad.cpp": "int x;\n",
                 "tests/fail/missing_header_a.cpp": "int x;\n",
                 "tests/CMakeLists.txt": "cppreflectui_test(direct)\ncppreflectui_test(other)\n"}
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text)
        config = {"headers": {"include/crui/a.hpp": {"tests": "^direct$|fail_a_|fail_missing_header_a",
                                                     "targets": "direct other nowhere"}}}
        self.assertEqual(mapping.mistakes(config, root), [
            "include/crui/a.hpp: fail_a_bad does not include it",
            "include/crui/a.hpp: other does not include it",
            "include/crui/a.hpp: the sources of the target nowhere were not found"])


if __name__ == "__main__":
    unittest.main()
