#!/usr/bin/env python3
"""Tests of tools/check_includes.py. Run: python3 tools/test_check_includes.py"""

import contextlib
import io
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_includes as tool  # noqa: E402

TABLE, _ = tool.load_table()


def check(files: dict[str, str], main: str = "main.cpp", exact: bool = False) -> list[str]:
    """The problems of `main`, with the other files beside it."""
    with tempfile.TemporaryDirectory() as directory:
        root = pathlib.Path(directory)
        for name, text in files.items():
            (root / name).write_text(text)
        return [p.split(": ", 1)[1] for p in tool.problems(root / main, TABLE, exact)]


class ThroughIncludeDirectories(unittest.TestCase):
    """A header reached through an include directory of the target counts, as one beside the file does."""

    def layout(self, root: pathlib.Path) -> pathlib.Path:
        (root / "include" / "design").mkdir(parents=True)
        (root / "src").mkdir()
        (root / "include" / "design" / "design.hpp").write_text("#include <crui/list.hpp>\n")
        main = root / "src" / "main.cpp"
        main.write_text('#include <crui/crui.hpp>\n#include "design/design.hpp"\ncrui::list<int, 2> rows;\n')
        return main

    def test_the_include_of_a_header_reached_through_a_directory_satisfies_a_name(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            main = self.layout(root)
            self.assertEqual(tool.problems(main, TABLE, include_dirs=[root / "include"]), [])

    def test_without_the_directory_the_header_is_not_seen_and_the_include_is_reported(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            main = self.layout(root)
            self.assertEqual(len(tool.problems(main, TABLE)), 1)
            err = io.StringIO()
            with contextlib.redirect_stderr(err):
                tool.followed(main)
            self.assertIn('warning: check_includes.py could not find the include "design/design.hpp"', err.getvalue())

    def test_a_fetched_dependency_is_not_followed_and_its_missing_includes_are_not_said(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            main = self.layout(root)
            fetched = root / "build" / "_deps" / "lib-src" / "include"
            fetched.mkdir(parents=True)
            (fetched / "lib.h").write_text('#if 0\n#include "lib_conf.h"\n#endif\n')
            main.write_text(main.read_text() + "#include <lib.h>\n")
            err = io.StringIO()
            with contextlib.redirect_stderr(err):
                names = [f.name for f in tool.followed(main, [root / "include", fetched])]
            self.assertEqual(names, ["main.cpp", "design.hpp"])
            self.assertEqual(err.getvalue(), "")

    def test_a_header_found_in_a_dependencys_directory_is_found_and_not_read(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            main = self.layout(root)
            sdk = root / "sdk" / "include"
            sdk.mkdir(parents=True)
            (sdk / "sdk.h").write_text('#if 0\n#include "port.h"\n#endif\n')
            main.write_text(main.read_text() + '#include "sdk.h"\n')
            err = io.StringIO()
            with contextlib.redirect_stderr(err):
                names = [f.name for f in tool.followed(main, [root / "include"], [sdk])]
            self.assertEqual(names, ["main.cpp", "design.hpp"])
            self.assertEqual(err.getvalue(), "")  # the quoted include is found, and sdk.h is not read
            with contextlib.redirect_stderr(err):
                names = [f.name for f in tool.followed(main, [root / "include", sdk])]
            self.assertEqual(names, ["main.cpp", "design.hpp", "sdk.h"])  # as an include directory it is read
            self.assertIn('could not find the include "port.h"', err.getvalue())

    def test_a_source_of_a_dependency_is_kept_and_its_includes_are_its_own(self):
        import include_graph
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            main = self.layout(root)
            sdk = root / "sdk"
            sdk.mkdir()
            (sdk / "part.cpp").write_text('#include "part.hpp"\n#include "gone.h"\n')
            (sdk / "part.hpp").write_text("")
            err = io.StringIO()
            with contextlib.redirect_stderr(err):
                files, unresolved = include_graph.files_of([main, sdk / "part.cpp"], [root / "include"], [sdk])
            self.assertEqual([f.name for f in files], ["main.cpp", "part.cpp", "design.hpp"])
            self.assertEqual(unresolved, [])

    def test_a_command_line_says_which_directories_are_a_dependencys(self):
        from include_graph import split_dependency_dirs, split_include_dirs
        theirs, rest = split_dependency_dirs(["--dependency", "sdk", "-I", "a", "-Ib", "main.cpp"])
        self.assertEqual((theirs, rest), ([pathlib.Path("sdk")], ["-I", "a", "-Ib", "main.cpp"]))
        self.assertEqual(split_include_dirs(rest), ([pathlib.Path("a"), pathlib.Path("b")], ["main.cpp"]))

    def test_followed_gives_the_header_of_the_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            main = self.layout(root)
            names = [f.name for f in tool.followed(main, [root / "include"])]
            self.assertEqual(names, ["main.cpp", "design.hpp"])


class CheckIncludes(unittest.TestCase):
    def test_a_name_of_an_opt_in_header_needs_it(self):
        found = check({"main.cpp": "#include <crui/crui.hpp>\ncrui::list<int, 2> rows;\n"})
        self.assertEqual(found, ["crui::list needs #include <crui/list.hpp>"])

    def test_the_line_of_the_name_is_given(self):
        problems = []
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "main.cpp"
            path.write_text("#include <crui/crui.hpp>\n\nconstexpr auto t = crui::theme({});\n")
            problems = tool.problems(path, TABLE)
        self.assertTrue(problems[0].endswith("main.cpp:3: crui::theme needs #include <crui/theme.hpp>"))

    def test_the_header_or_all_hpp_satisfies_it(self):
        self.assertEqual(check({"main.cpp": "#include <crui/list.hpp>\ncrui::list<int, 2> rows;\n"}), [])
        self.assertEqual(check({"main.cpp": "#include <crui/all.hpp>\ncrui::list<int, 2> rows;\n"}), [])

    def test_a_header_that_includes_it_satisfies_it(self):
        # crui/look.hpp includes crui/list.hpp.
        self.assertEqual(check({"main.cpp": "#include <crui/look.hpp>\ncrui::list<int, 2> rows;\n"}), [])

    def test_a_header_of_the_user_counts(self):
        files = {"parts.hpp": "#pragma once\n#include <crui/list.hpp>\n", "main.cpp": '#include "parts.hpp"\ncrui::list<int, 2> rows;\n'}
        self.assertEqual(check(files), [])

    def test_comments_and_strings_are_not_read(self):
        text = '#include <crui/crui.hpp>\n// crui::list<int, 2>\nconst char* s = "crui::theme";\n/* crui::look */\n'
        self.assertEqual(check({"main.cpp": text}), [])

    def test_a_name_of_the_core_needs_nothing(self):
        self.assertEqual(check({"main.cpp": "#include <crui/crui.hpp>\nconstexpr auto ui = crui::label();\n"}), [])

    def test_bind_of_a_member_needs_the_list(self):
        found = check({"main.cpp": "#include <crui/crui.hpp>\nauto b = crui::bind(&row::name);\n"})
        self.assertEqual(found, ["crui::bind(&row::field) needs #include <crui/list.hpp>"])

    def test_an_overload_in_a_header_that_includes_the_first_belongs_to_the_first(self):
        self.assertEqual(TABLE["shown"], ["crui/shown.hpp"])  # crui/navigator.hpp adds one of its own
        self.assertIn("crui/list.hpp", TABLE["each"])

    def test_exact_reports_an_unused_header_and_all_hpp(self):
        unused = check({"main.cpp": "#include <crui/crui.hpp>\n#include <crui/theme.hpp>\n"}, exact=True)
        self.assertEqual(unused, ["<crui/theme.hpp> is included and not used"])
        everything = check({"main.cpp": "#include <crui/all.hpp>\n"}, exact=True)
        self.assertEqual(everything, ["includes <crui/all.hpp>; an example includes the headers it uses"])

    def test_the_table_names_each_opt_in_header(self):
        headers = {h for hs in TABLE.values() for h in hs}
        for header in ("crui/theme.hpp", "crui/look.hpp", "crui/font.hpp", "crui/scaled_font.hpp", "crui/image.hpp",
                       "crui/encoded_image.hpp", "crui/list.hpp", "crui/repeat.hpp", "crui/runtime.hpp", "crui/one_of.hpp",
                       "crui/pointer.hpp"):
            self.assertIn(header, headers)
        self.assertNotIn("crui/crui.hpp", headers)

    def test_the_build_form_writes_a_stamp_and_a_depfile(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            (root / "parts.hpp").write_text("#pragma once\n#include <crui/list.hpp>\n")
            (root / "main.cpp").write_text('#include "parts.hpp"\ncrui::list<int, 2> rows;\n')
            stamp, depfile = root / "out" / "main.stamp", root / "out" / "main.d"
            self.assertEqual(tool.build([str(stamp), str(depfile), str(root / "main.cpp")]), 0)
            self.assertTrue(stamp.exists())
            depends = depfile.read_text()
            self.assertIn("main.cpp", depends)
            self.assertIn("parts.hpp", depends)
            self.assertIn("headers.json", depends)

    def test_the_build_form_fails_on_a_header_of_the_program(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            (root / "parts.hpp").write_text("#pragma once\ncrui::list<int, 2> rows;\n")
            (root / "main.cpp").write_text('#include "parts.hpp"\n')
            stamp = root / "main.stamp"
            self.assertEqual(tool.build([str(stamp), str(root / "main.d"), str(root / "main.cpp")]), 1)
            self.assertFalse(stamp.exists())


if __name__ == "__main__":
    unittest.main()
