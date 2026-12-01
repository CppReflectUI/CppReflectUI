#!/usr/bin/env python3
"""Tests of tools/check_contrast.py. Run: python3 tools/test_check_contrast.py"""

import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_contrast as cc  # noqa: E402

CSS = """
:root { --bg: #ffffff; --panel: #ffffff; --ink: #000000; --muted: #777777; --accent: #000000; --accent-ink: #ffffff;
        --ok: #000000; --plan: #000000; --line-strong: #000000; --code-bg: #000000; --code-ink: #ffffff;
        --code-c: #ffffff; --code-k: #ffffff; --code-s: #ffffff; --code-n: #ffffff; --code-t: #ffffff;
        --code-e: #ffffff; }
@media (prefers-color-scheme: dark) { :root { --bg: #000000; --panel: #000000; --ink: #ffffff; --muted: #888888;
        --accent: #ffffff; --accent-ink: #000000; --ok: #ffffff; --plan: #ffffff; --line-strong: #ffffff; } }
"""


class Contrast(unittest.TestCase):
    def test_black_on_white_is_21(self):
        self.assertAlmostEqual(cc.ratio("#000000", "#ffffff"), 21.0, places=1)

    def test_the_ratio_does_not_depend_on_the_order(self):
        self.assertEqual(cc.ratio("#123456", "#fedcba"), cc.ratio("#fedcba", "#123456"))

    def test_a_grey_below_4_5_is_named_with_its_theme_and_its_use(self):
        found = cc.problems(CSS)
        self.assertTrue(any(f.startswith("light: secondary text") and "needs 4.5" in f for f in found), found)

    def test_a_pair_that_passes_is_not_reported(self):
        self.assertFalse(any("body text" in f for f in cc.problems(CSS)))

    def test_the_dark_block_is_laid_over_the_light_one(self):
        self.assertEqual(cc.themes(CSS)["dark"]["ink"], "#ffffff")
        self.assertEqual(cc.themes(CSS)["dark"]["code-bg"], "#000000")  # not redefined: the light value stays

    def test_a_pair_with_a_missing_colour_is_reported(self):
        found = cc.problems(CSS.replace("--ok: #000000;", ""))
        self.assertTrue(any("--ok" in f and "not a colour" in f for f in found))

    def test_the_stylesheet_of_the_site_passes_in_both_themes(self):
        self.assertEqual(cc.problems(), [])


if __name__ == "__main__":
    unittest.main()
