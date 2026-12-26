#!/usr/bin/env python3
"""Tests of tools/check_allocations.py on output of nm: ctest check_allocations_tool."""

import contextlib
import io
import pathlib
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_allocations as tool  # noqa: E402

# GNU nm of an archive built for a 32-bit chip.
ARCHIVE = """\
libmain.a:follow_route.cpp.obj:         U heap_caps_malloc
libmain.a:follow_route.cpp.obj:         U xTaskCreatePinnedToCoreWithCaps
libmain.a:songs_in.cpp.obj:         U operator new[](unsigned int, std::nothrow_t const&)
libmain.a:songs_in.cpp.obj:         U operator delete[](void*)
libmain.a:songs_in.cpp.obj:         U std::nothrow
libmain.a:songs_in.cpp.obj: 00000000 T play()
"""
# Apple's nm of a Mach-O object: a _ before each C name.
MACH_O = """\
/b/main.cpp.o:                  U _lv_malloc
/b/main.cpp.o:                  U _lv_free
/b/main.cpp.o:                  U __Unwind_Resume
/b/main.cpp.o: 0000000000000000 T _malloc
"""


def check(listing: str, known: str, *options: str):
    """(exit code, standard error, the known file afterwards, whether the stamp is there)."""
    with tempfile.TemporaryDirectory() as d:
        root = pathlib.Path(d)
        (root / "known").write_text(known, encoding="utf-8")
        argv = ["--nm", "nm", "--known", str(root / "known"), "--stamp", str(root / "stamp"), *options, "a.o"]
        err = io.StringIO()
        with mock.patch.object(tool, "listing_of", return_value=listing), contextlib.redirect_stderr(err):
            code = tool.main(argv)
        return code, err.getvalue(), (root / "known").read_text(encoding="utf-8"), (root / "stamp").exists()


def lines(*names: str, function: str = "malloc") -> str:
    return "".join(f"x.o:                  U {name}\n" for name in names or (function,))


class Sites(unittest.TestCase):
    def test_an_archive(self):
        self.assertEqual(tool.sites_of(ARCHIVE), {
            ("follow_route.cpp", "heap_caps_malloc"),
            ("follow_route.cpp", "xTaskCreatePinnedToCoreWithCaps"),
            ("songs_in.cpp", "operator new[]")})

    def test_mach_o_names_lose_their_underscore_and_a_definition_is_no_site(self):
        self.assertEqual(tool.sites_of(MACH_O), {("main.cpp", "lv_malloc")})

    def test_what_frees_reads_or_is_static_is_no_site(self):
        listing = lines("free", "operator delete(void*)", "lv_free", "heap_caps_free", "heap_caps_get_free_size",
                        "heap_caps_get_allocated_size", "heap_caps_malloc_extmem_enable", "xQueueGenericCreateStatic",
                        "xTaskCreateStaticPinnedToCore", "xStreamBufferGenericCreateStatic", "my_malloc",
                        "Pool::operator new(unsigned long)")
        self.assertEqual(tool.sites_of(listing), set())

    def test_every_form_of_operator_new(self):
        listing = lines("operator new(unsigned long)", "operator new(unsigned long, std::align_val_t)")
        self.assertEqual(tool.sites_of(listing), {("x", "operator new")})

    def test_objects_that_only_hold_lto_code_are_refused(self):
        with self.assertRaisesRegex(tool.CheckError, "LTO"):
            tool.sites_of("x.o: 00000001 C __gnu_lto_slim\n")


class Check(unittest.TestCase):
    def test_a_listed_site_passes_and_writes_the_stamp(self):
        code, err, _, stamp = check(lines(), "# why\nx malloc: once at start\n")
        self.assertEqual((code, err, stamp), (0, "", True))

    def test_a_star_covers_every_object(self):
        listing = MACH_O + "/b/other.cpp.o:                  U _lv_malloc\n"
        self.assertEqual(check(listing, "* lv_malloc: the library's frames\n")[0], 0)

    def test_a_site_that_is_not_listed_fails(self):
        code, err, _, stamp = check(lines(), "")
        self.assertEqual((code, stamp), (1, False))
        self.assertIn("x calls malloc (the C heap) and", err)
        self.assertIn("make it static storage, or list it in", err)

    def test_a_listed_site_that_no_longer_occurs_fails(self):
        code, err, _, _ = check("", "x malloc: once\n* lv_malloc: frames\n")
        self.assertEqual(code, 1)
        self.assertIn('lists "x malloc", which occurs no more: remove the line', err)
        self.assertIn('lists "* lv_malloc"', err)

    def test_a_reason_that_is_todo_fails(self):
        code, err, _, _ = check(lines(), "x malloc: TODO say why\n")
        self.assertEqual(code, 1)
        self.assertIn("has no reason yet", err)

    def test_a_line_with_no_reason_or_no_allocation_function_or_twice_is_refused(self):
        for known, message in (("x malloc:\n", "not '<object>"), ("x malloc\n", "not '<object>"),
                               ("x free: no\n", "no allocation function"), ("x malloc: a\nx malloc: b\n", "twice")):
            code, err, _, _ = check(lines(), known)
            self.assertEqual(code, 2, known)
            self.assertIn(message, err)

    def test_update_keeps_reasons_drops_what_is_gone_and_marks_what_is_new(self):
        listing = lines("malloc", "operator new[](unsigned long)") + MACH_O
        known = "# the header\nx malloc: once\ny calloc: gone\n* lv_malloc: frames\n"
        code, _, written, _ = check(listing, known, "--update")
        self.assertEqual(code, 0)
        self.assertEqual(written, "# the header\n* lv_malloc: frames\nx malloc: once\n"
                                  "x operator new[]: TODO say why\n")


if __name__ == "__main__":
    unittest.main()
