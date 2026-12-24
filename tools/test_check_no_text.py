#!/usr/bin/env python3
"""Tests of tools/check_no_text.py: ctest check_no_text_tool."""

import contextlib
import io
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_no_text as tool  # noqa: E402

PROGBITS, STRTAB, NOBITS, ALLOC = 1, 3, 8, 2


def elf(sections, wide=False) -> bytes:
    """An ELF file of `sections`, each (name, type, flags, bytes), laid out as a linker would."""
    header_size, entry = (64, 64) if wide else (52, 40)
    names = b"\0" + b"".join(s[0].encode() + b"\0" for s in sections) + b".shstrtab\0"
    body, table = b"", [bytes(entry)]
    form = "<IIQQQQIIQQ" if wide else "<IIIIIIIIII"
    for name, kind, flags, data in [*sections, (".shstrtab", STRTAB, 0, names)]:
        offset = header_size + len(body)
        table.append(struct.pack(form, names.index(name.encode() + b"\0"), kind, flags, 0, offset, len(data), 0, 0, 1, 0))
        body += data
    start = header_size + len(body)
    head = bytearray(header_size)
    head[:6] = b"\x7fELF" + bytes([2 if wide else 1, 1])
    struct.pack_into("<Q" if wide else "<I", head, 40 if wide else 32, start)
    struct.pack_into("<HHH", head, 58 if wide else 46, entry, len(table), len(table) - 1)
    return bytes(head) + body + b"".join(table)


def run(data: bytes, forbidden: str, known: str | None = None, *options: str):
    """(exit code, standard output, standard error) of the tool on a file of `data`."""
    with tempfile.TemporaryDirectory() as d:
        root = pathlib.Path(d)
        (root / "program").write_bytes(data)
        (root / "forbidden").write_text(forbidden, encoding="utf-8")
        argv = [str(root / "program"), "--forbidden", str(root / "forbidden"), *options]
        if known is not None:
            (root / "known").write_text(known, encoding="utf-8")
            argv += ["--known", str(root / "known")]
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = tool.main(argv)
        return code, out.getvalue(), err.getvalue()


class Search(unittest.TestCase):
    def test_a_text_is_named_with_its_offset(self):
        code, _, err = run(b"ab\0KING STREET\0", "KING STREET\n")
        self.assertEqual(code, 1)
        self.assertIn("the text 'KING STREET' at offset 0x3", err)

    def test_a_program_without_the_texts_passes(self):
        self.assertEqual(run(b"nothing here\0", "KING STREET\n")[0], 0)

    def test_each_text_that_is_there_is_named(self):
        _, _, err = run(b"one\0two\0", "one\ntwo\nthree\n")
        self.assertIn("'one'", err)
        self.assertIn("'two'", err)
        self.assertNotIn("'three'", err)

    def test_a_text_is_bytes_of_utf8(self):
        self.assertEqual(run("\0Żółć 12°\0".encode(), "Żółć 12°\n")[0], 1)

    def test_a_text_inside_a_longer_one_counts(self):
        self.assertEqual(run(b"VOICEMAIL\0", "MAIL\n")[0], 1)

    def test_whole_leaves_out_the_tail_and_the_head_of_a_longer_text(self):
        for data in (b"VOICEMAIL\0", b"MAIL %d\0", b"NO MAIL\0"):
            self.assertEqual(run(data, "MAIL\n", None, "--whole")[0], 0, data)

    def test_whole_finds_a_string_after_a_nul_after_binary_bytes_and_at_the_start(self):
        for data in (b"x\0MAIL\0", b"\x07MAIL\0\0\0", b"MAIL\0", b"MAIL", b"VOICEMAIL\0MAIL\0"):
            self.assertEqual(run(data, "MAIL\n", None, "--whole")[0], 1, data)

    def test_the_list_has_comments_empty_lines_and_escapes(self):
        self.assertEqual(run(b"#1\0", "# a comment\n\n\\#1\n")[0], 1)
        self.assertEqual(run(b"a\nb\0", "a\\nb\n")[0], 1)
        self.assertEqual(run(b"a comment", "# a comment\n")[0], 0)

    def test_an_unknown_escape_is_refused(self):
        code, _, err = run(b"", "a\\qb\n")
        self.assertEqual(code, 2)
        self.assertIn("unknown escape", err)


class Elf(unittest.TestCase):
    def test_only_the_loaded_sections_are_searched_and_the_section_is_named(self):
        for wide in (False, True):
            data = elf([(".rodata", PROGBITS, ALLOC, b"\0LUNCH\0"), (".debug_str", PROGBITS, 0, b"\0DINNER\0"),
                        (".bss", NOBITS, ALLOC, b"\0SWIM\0")], wide)
            code, _, err = run(data, "LUNCH\nDINNER\nSWIM\n", None, "--whole")
            self.assertEqual(code, 1)
            self.assertIn("'LUNCH' in .rodata", err)
            self.assertNotIn("DINNER", err)
            self.assertNotIn("SWIM", err)

    def test_an_elf_file_with_no_sections_is_refused_not_passed(self):
        code, _, err = run(b"\x7fELF\x01\x01" + bytes(46), "LUNCH\n")
        self.assertEqual(code, 2)
        self.assertIn("no section table", err)


class Known(unittest.TestCase):
    def test_a_known_text_is_reported_and_does_not_fail(self):
        code, out, err = run(b"\0LUNCH\0", "LUNCH\n", "LUNCH\n")
        self.assertEqual((code, err), (0, ""))
        self.assertIn("known, not fixed yet", out)

    def test_a_known_text_that_is_gone_fails(self):
        code, _, err = run(b"", "LUNCH\n", "LUNCH\n")
        self.assertEqual(code, 1)
        self.assertIn("found no more", err)

    def test_a_known_text_that_is_not_forbidden_fails(self):
        code, _, err = run(b"\0LUNCH\0", "DINNER\n", "LUNCH\n")
        self.assertEqual(code, 1)
        self.assertIn("is not forbidden", err)

    def test_the_stamp_is_written_only_on_success(self):
        with tempfile.TemporaryDirectory() as d:
            stamp = pathlib.Path(d) / "stamp"
            with contextlib.redirect_stderr(io.StringIO()):
                run(b"LUNCH", "LUNCH\n", None, "--stamp", str(stamp))
                self.assertFalse(stamp.exists())
                run(b"", "LUNCH\n", None, "--stamp", str(stamp))
                self.assertTrue(stamp.exists())

PROJECT = """cmake_minimum_required(VERSION 3.30)
project(shipped C)
include("{module}")
add_executable(shipped main.c)
cppreflectui_forbid_text(shipped forbidden.txt WHOLE)
"""
MODULE = pathlib.Path(__file__).resolve().parent.parent / "cmake" / "forbid_text.cmake"


# Ninja only: a make that compares whole seconds does not link again within one.
@unittest.skipUnless(all(map(shutil.which, ("cmake", "cc", "ninja"))), "needs cmake, ninja and a C compiler")
class Build(unittest.TestCase):
    """cmake/forbid_text.cmake on a program of one C file."""

    def build(self, root: pathlib.Path, said: str) -> subprocess.CompletedProcess:
        (root / "main.c").write_text(f'#include <stdio.h>\nint main(void) {{ puts("{said}"); return 0; }}\n')
        return subprocess.run(["cmake", "--build", str(root / "build")], capture_output=True, text=True)

    def test_the_build_fails_until_the_text_is_gone(self):
        with tempfile.TemporaryDirectory() as d:
            root = pathlib.Path(d)
            (root / "CMakeLists.txt").write_text(PROJECT.format(module=MODULE.as_posix()))
            (root / "forbidden.txt").write_text("LUNCH WITH SAM\n")
            (root / "main.c").write_text("int main(void) { return 0; }\n")
            subprocess.run(["cmake", "-G", "Ninja", "-S", str(root), "-B", str(root / "build")], check=True, capture_output=True)
            for _ in ("first", "again"):
                failed = self.build(root, "LUNCH WITH SAM")
                self.assertNotEqual(failed.returncode, 0)
                self.assertIn("'LUNCH WITH SAM'", failed.stdout + failed.stderr)
            fixed = self.build(root, "NO CALENDAR")
            self.assertEqual(fixed.returncode, 0, fixed.stdout + fixed.stderr)


if __name__ == "__main__":
    unittest.main()
