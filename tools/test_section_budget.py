#!/usr/bin/env python3
"""Tests of tools/section_budget.py."""

import contextlib
import io
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import section_budget as budget  # noqa: E402

SIZES = """\
watch.elf  :
section              size         addr
.dram0.dummy       107008   1070104576
.dram0.data         44962   1070211584
.dram0.bss          53288   1070256552
.ext_ram.bss      1540736   1009188864
Total             9000000
"""


class Budget(unittest.TestCase):
    sizes = budget.sections_of(SIZES)

    def test_the_sections_are_read_and_the_total_is_none(self):
        self.assertEqual(self.sizes[".dram0.data"], 44962)
        self.assertNotIn("Total", self.sizes)
        self.assertNotIn("section", self.sizes)

    def test_a_sum_at_the_budget_fits(self):
        said, fits = budget.judge(self.sizes, [".dram0.data", ".dram0.bss"], 98250)
        self.assertTrue(fits)
        self.assertIn("98250 bytes of 98250, 0 free", said)

    def test_one_byte_over_does_not(self):
        said, fits = budget.judge(self.sizes, [".dram0.data", ".dram0.bss"], 98249)
        self.assertFalse(fits)
        self.assertIn("1 over the budget of 98249", said)

    def test_a_section_the_program_lacks_does_not_pass(self):
        said, fits = budget.judge(self.sizes, [".dram0.data", ".data"], 10**9)
        self.assertFalse(fits)
        self.assertIn("no section .data", said)

    def test_the_status_says_it(self):
        with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()) as said:
            path = os.path.join(folder, "sizes.txt")
            with open(path, "w", encoding="utf-8") as file:
                file.write(SIZES)
            self.assertEqual(budget.main(["--most", "98250", "--sizes", path, ".dram0.data", ".dram0.bss"]), 0)
            self.assertEqual(budget.main(["--most", "5", "--sizes", path, ".dram0.bss"]), 1)
            self.assertIn("section_budget: .dram0.bss: 53288 bytes, 53283 over the budget of 5", said.getvalue())

    def test_a_budget_file_says_where_its_number_comes_from(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "budget")
            with open(path, "w", encoding="utf-8") as file:
                file.write("# measured on the board\n\n98250\n")
            self.assertEqual(budget.budget_in(path), 98250)
            with open(path, "w", encoding="utf-8") as file:
                file.write("98250\n12\n")
            with self.assertRaises(SystemExit):
                budget.budget_in(path)


if __name__ == "__main__":
    unittest.main()
