#!/usr/bin/env python3
"""Tests of tools/list_sample_texts.py: ctest list_sample_texts_tool."""

import contextlib
import io
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_no_text  # noqa: E402
import list_sample_texts as tool  # noqa: E402


def listed(files: dict[str, str], *, product=(), skip=()):
    """(listed, also said elsewhere) of a tree of `files`; those named in `product` are no samples."""
    with tempfile.TemporaryDirectory() as d:
        root = pathlib.Path(d)
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text, encoding="utf-8")
        samples = [root / name for name in files if name not in product]
        return tool.sample_texts(samples, [root / name for name in product], skip)


def marked(text: str) -> str:
    return f"// sample: begin\n{text}\n// sample: end\n"


class Samples(unittest.TestCase):
    def test_a_file_named_sample_is_sample_whole(self):
        self.assertEqual(listed({"sample_route.hpp": '#include "route.hpp"\nauto s = "KING STREET";\n'})[0],
                         ["KING STREET"])

    def test_only_the_marked_lines_of_another_file_are_sample(self):
        only, _ = listed({"page.cpp": 'auto a = "TITLE";\n' + marked('auto t = "NIGHT DRIVE";') + 'auto b = "END";\n'})
        self.assertEqual(only, ["NIGHT DRIVE"])

    def test_a_text_that_the_product_says_too_is_not_listed(self):
        files = {"page.cpp": marked('f("RUN"); f("LUNCH");') + 'f("RUN");\n', "main.cpp": 'g("LUNCH BOX");\n'}
        self.assertEqual(listed(files, product=("main.cpp",)), (["LUNCH"], ["RUN"]))

    def test_a_literal_that_is_only_measured_is_not_read(self):
        files = {"page.cpp": marked('f("THU 10 DEC", "A");') + 'char b[sizeof "THU 10 DEC"]; char c[sizeof("A")];\n'}
        self.assertEqual(listed(files)[0], ["A", "THU 10 DEC"])

    def test_the_product_leaves_out_its_own_skipped_names(self):
        with tempfile.TemporaryDirectory() as d:
            root = pathlib.Path(d)
            (root / "board" / "tests").mkdir(parents=True)
            (root / "sample_a.cpp").write_text('f("home");')
            (root / "board" / "tests" / "networks.cpp").write_text('f("home");')
            samples, product = [root / "sample_a.cpp"], [root / "board"]
            self.assertEqual(tool.sample_texts(samples, product), ([], ["home"]))
            self.assertEqual(tool.sample_texts(samples, product, product_skip=["tests"]), (["home"], []))

    def test_the_product_has_no_samples(self):
        files = {"sample_a.cpp": 'f("A");', "board.cpp": 'void take_a_sample() { log("A"); }'}
        self.assertEqual(listed(files, product=("board.cpp",)), ([], ["A"]))

    def test_comments_and_includes_hold_no_text(self):
        source = '#include "a.hpp"\n// "one"\n/* "two" */\nauto c = \'"\'; int n = 1\'000; f("three");'
        self.assertEqual(listed({"sample_a.cpp": source})[0], ["three"])

    def test_literals_are_read_as_the_compiler_reads_them(self):
        source = 'f("12\\xc2\\xb0 " /* and */ "\\"C\\"\\n", R"x(a\\b)x", "cut\\0here", u8"\\u017b", "");'
        self.assertEqual(listed({"sample_a.cpp": source})[0], sorted(['12° "C"\n', "a\\b", "cut", "Ż"]))

    def test_a_skipped_name_is_left_out(self):
        files = {"a/sample_a.cpp": 'f("A");', "a/scenarios/sample_b.cpp": 'f("B");'}
        with tempfile.TemporaryDirectory() as d:
            for name, text in files.items():
                (pathlib.Path(d) / name).parent.mkdir(parents=True, exist_ok=True)
                (pathlib.Path(d) / name).write_text(text)
            self.assertEqual(tool.sample_texts([pathlib.Path(d)], [], ["scenarios"])[0], ["A"])
            # What is skipped among the samples is still read in the product, which names its own main.cpp.
            (pathlib.Path(d) / "a" / "main.cpp").write_text('f("A");')
            self.assertEqual(tool.sample_texts([pathlib.Path(d)], [pathlib.Path(d) / "a" / "main.cpp"],
                                               ["scenarios", "main.cpp"]), ([], ["A"]))


class Refusals(unittest.TestCase):
    def test_a_sample_function_outside_the_marks_is_refused_with_its_line(self):
        for definition in ("void set_sample_day() {", "static std::array<int, 2>\nsample_week(int from) noexcept {"):
            with self.assertRaisesRegex(tool.SourceError, "page.cpp:[23]: .*sample_"):
                listed({"page.cpp": f"\n{definition}\n}}\n"})

    def test_a_call_and_a_declaration_are_no_definition(self):
        source = 'void set_sample_day();\nvoid f() {\n  set_sample_day();\n  if (more_samples()) {\n  }\n}\n'
        listed({"page.cpp": source})

    def test_a_marked_sample_function_is_fine(self):
        self.assertEqual(listed({"page.cpp": marked('void set_sample_day() { f("10:09"); }')})[0], ["10:09"])

    def test_marks_out_of_turn_are_refused(self):
        for source in ("// sample: begin\n", "// sample: end\n", "// sample: begin\n// sample: begin\n"):
            with self.assertRaises(tool.SourceError):
                listed({"page.cpp": source})

    def test_a_list_of_nothing_fails(self):
        with tempfile.TemporaryDirectory() as d, contextlib.redirect_stderr(io.StringIO()) as err:
            (pathlib.Path(d) / "page.cpp").write_text("int a;")
            self.assertEqual(tool.main(["--out", f"{d}/list", "--samples", f"{d}/page.cpp"]), 1)
        self.assertIn("no sample text", err.getvalue())


class Written(unittest.TestCase):
    def test_the_check_reads_back_what_was_listed(self):
        with tempfile.TemporaryDirectory() as d:
            (pathlib.Path(d) / "sample_a.cpp").write_text('f("#1", "a\\nb", "c\\\\d");')
            self.assertEqual(tool.main(["--out", f"{d}/list", "--samples", f"{d}/sample_a.cpp"]), 0)
            self.assertEqual(check_no_text.read_list(pathlib.Path(d) / "list"), ["#1", "a\nb", "c\\d"])

REPOSITORY = pathlib.Path(__file__).resolve().parent.parent
PORT = REPOSITORY / "ports" / "esp32s3_amoled_175"


class Watch(unittest.TestCase):
    """The watch of examples/watch, with the arguments of examples/watch/sample_texts.cmake."""

    def test_its_samples_are_listed_and_the_known_hits_are_among_them(self):
        only, _ = tool.sample_texts([REPOSITORY / "examples" / "watch"], [PORT / "watch" / "main", PORT / "board"],
                                    ["main.cpp", "scenarios", "tests", "platform"], ["tests"])
        for text in ("KING STREET", "NIGHT DRIVE", "home", "Neighbour 5", "STAND-UP", "10:09"):
            self.assertIn(text, only)
        known = check_no_text.read_list(PORT / "watch" / "known_sample_texts.txt")
        self.assertEqual([text for text in known if text not in only], [])


if __name__ == "__main__":
    unittest.main()
