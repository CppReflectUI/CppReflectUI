#!/usr/bin/env python3
"""Tests of tools/check_site.py. Run: python3 tools/test_check_site.py"""

import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_site  # noqa: E402


def page(text: str) -> check_site.Page:
    found = check_site.Page()
    found.feed(text)
    return found


class Loads(unittest.TestCase):
    def test_a_stylesheet_from_another_site_is_refused(self):
        found = page('<link rel="stylesheet" href="https://example.org/a.css">')
        self.assertTrue(check_site.reference_problems("index.html", found, {}))

    def test_a_canonical_address_on_the_site_s_domain_loads_nothing(self):
        found = page('<link rel="canonical" href="https://cppreflectui.github.io/status.html">')
        self.assertEqual(check_site.reference_problems("index.html", found, {}), [])

    def test_an_alternate_form_loads_nothing(self):
        self.assertFalse(check_site.loads("link", "href", "alternate"))

    def test_an_icon_loads(self):
        self.assertTrue(check_site.loads("link", "href", "icon"))

    def test_an_image_loads(self):
        self.assertTrue(check_site.loads("img", "src"))


if __name__ == "__main__":
    unittest.main()
