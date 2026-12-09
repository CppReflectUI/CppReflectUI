#!/usr/bin/env python3
"""Unit tests of tools/roadmap.py: python3 tools/test_roadmap.py"""

import copy
import pathlib
import sys
import unittest
import urllib.parse

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import roadmap  # noqa: E402

ITEM = {"id": "child-nodes", "title": "Children", "milestone": "0.3", "size": "M", "state": "planned",
        "what": "Tabs as nodes.", "unblocks": ["LVGL's examples"], "gap": "add-calls"}


def data(**change):
    item = dict(copy.deepcopy(ITEM), **change)
    return {"updated": "2026-01-01", "sizes": {"S": "a week", "M": "a month", "L": "more"},
            "states": {"planned": "Planned", "partial": "Partial"},
            "milestones": [{"id": "0.3", "title": "0.3", "what": "Next."}], "items": [item]}


class Problems(unittest.TestCase):
    def test_good_data_has_none(self):
        self.assertEqual(roadmap.problems(data()), [])

    def test_an_unknown_size_is_refused(self):
        self.assertTrue(any("size XL" in p for p in roadmap.problems(data(size="XL"))))

    def test_an_unknown_milestone_is_refused(self):
        self.assertTrue(any("milestone" in p for p in roadmap.problems(data(milestone="1.0"))))

    def test_a_gap_the_status_page_has_not_is_refused(self):
        self.assertTrue(any("no gap" in p for p in roadmap.problems(data(gap="nothing"))))

    def test_a_source_that_does_not_exist_is_refused(self):
        found = roadmap.problems(data(source="docs/research/none.md"))
        self.assertTrue(any("does not exist" in p for p in found))

    def test_an_item_without_what_it_unblocks_is_refused(self):
        self.assertTrue(any("no unblocks" in p for p in roadmap.problems(data(unblocks=[]))))

    def test_an_id_used_twice_is_refused(self):
        twice = data()
        twice["items"].append(copy.deepcopy(ITEM))
        self.assertTrue(any("used twice" in p for p in roadmap.problems(twice)))

    def test_the_data_of_the_repository_has_none(self):
        import json
        self.assertEqual(roadmap.problems(json.loads(roadmap.DATA.read_text())), [])


class Links(unittest.TestCase):
    def test_the_repository_says_what_1_0_needs_and_what_holds_after_it(self):
        import json
        repository = json.loads(roadmap.DATA.read_text())
        self.assertIn("1.0", [m["id"] for m in repository["milestones"]])
        needed = {item["id"]: item for item in roadmap.items_of(repository, "1.0")}
        self.assertEqual(needed["stability"]["source"], "docs/stability.md")
        self.assertIn("[[deprecated]]", (roadmap.ROOT / "docs" / "stability.md").read_text())

    def test_the_fund_link_fills_in_the_template_and_the_item(self):
        query = urllib.parse.parse_qs(urllib.parse.urlparse(roadmap.fund_link(ITEM)).query)
        self.assertEqual(query["template"], ["partnership.yml"])
        self.assertEqual(query["item"], ["child-nodes"])

    def test_the_template_has_the_field_the_link_fills_in(self):
        template = (roadmap.ROOT / ".github" / "ISSUE_TEMPLATE" / "partnership.yml").read_text()
        self.assertIn("    id: item\n", template)

    def test_a_gap_links_the_status_page(self):
        self.assertEqual(roadmap.more_link(ITEM, ""), "status.html#gap-add-calls")


class Pages(unittest.TestCase):
    def test_the_section_has_a_row_with_size_and_link(self):
        html = roadmap.section(data())
        self.assertIn('id="roadmap-child-nodes"', html)
        self.assertIn(">M</td>", html)
        self.assertIn("Fund or build this", html)

    def test_a_state_other_than_planned_shows_a_pill(self):
        self.assertIn('class="pill part">Partial', roadmap.section(data(state="partial")))

    def test_the_markdown_has_a_line_an_item(self):
        text = roadmap.markdown(data())
        self.assertIn("- [Children](https://cppreflectui.github.io/status.html#gap-add-calls) (M): Tabs as nodes.", text)

    def test_a_page_without_the_block_stops(self):
        with self.assertRaises(SystemExit):
            roadmap.replaced("no block", "x", "page")


if __name__ == "__main__":
    unittest.main()
