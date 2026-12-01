#!/usr/bin/env python3
"""Tests of tools/design_page.py: the pictures of the design page are made of the token files.

Run: python3 tools/test_design_page.py
"""

import json
import pathlib
import re
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import design_page as dp  # noqa: E402

HEX = re.compile(r"#[0-9a-fA-F]{6}\b")
DAY, DARK = dp.load(dp.SIGNAL / "day.json"), dp.load(dp.SIGNAL / "dark.json")
MOTION, TYPE = dp.load(dp.SIGNAL / "motion.json"), dp.load(dp.SIGNAL / "type.json")
PAPER, COFFEE = dp.load(dp.PAPER), dp.load(dp.COFFEE)


def hexes_in(*docs):
    found = set()
    for doc in docs:
        found |= {m.group(0).lower() for m in HEX.finditer(json.dumps(doc))}
    return found


class Pictures(unittest.TestCase):
    def test_every_colour_in_a_picture_is_a_colour_of_a_token_file(self):
        allowed = hexes_in(DAY, DARK, PAPER, COFFEE) | {dp.CHANGED_TO}
        for name, text in dp.regions().items():
            used = {m.group(0).lower() for m in HEX.finditer(text)}
            if name.endswith("-json"):
                continue
            self.assertLessEqual(used, allowed, name)

    def test_a_swatch_for_each_colour_with_its_hex(self):
        text = dp.swatches(PAPER, list(dp.members(PAPER["color"])))
        for name, token in dp.members(PAPER["color"]).items():
            self.assertIn(token["$value"]["hex"], text)
            self.assertIn(f'data-token="color.{name}"', text)

    def test_a_spacing_bar_is_as_wide_as_its_token(self):
        text = dp.space_scale(PAPER, ["edge"])
        self.assertIn(f'width:{16 * dp.SPACE_BAR_SCALE}px', text)

    def test_the_corner_pair_takes_each_systems_radius(self):
        text = dp.radius_pair(PAPER, DAY)
        self.assertIn("border-radius:6px", text)
        self.assertIn("border-radius:0px", text)

    def test_the_specimen_is_set_in_the_size_and_family_of_the_token(self):
        text = dp.specimen(TYPE)
        self.assertIn("font-size:72px", text)
        self.assertIn("Barlow Condensed", text)

    def test_the_ring_is_as_wide_as_stroke_ring(self):
        self.assertIn(f'stroke-width="{dp.px_of(dp.value(PAPER, "stroke.ring"))}"', dp.ring_picture(PAPER))

    def test_the_curve_of_a_cubic_bezier_token_has_its_four_numbers(self):
        for name, token in dp.members(MOTION["ease"]).items():
            x1, y1, x2, y2 = token["$value"]
            path = dp.bezier_path(token["$value"])
            s, pad = dp.CURVE_BOX, dp.CURVE_PAD
            self.assertIn(f"C{pad + x1 * s:g} {pad + (1 - y1) * s:g} {pad + x2 * s:g} {pad + (1 - y2) * s:g}", path, name)

    def test_a_duration_bar_is_in_proportion(self):
        text = dp.motion_picture(MOTION)
        self.assertIn(f"width:{dp.DURATION_BAR:g}px", text)  # the longest token, settle
        self.assertIn(f"width:{dp.DURATION_BAR * 120 / 480:g}px", text)

    def test_the_alias_chain_resolves_through_signal_in_both_modes(self):
        text = dp.alias_chain(COFFEE, DAY, DARK)
        for mode, doc in (("day", DAY), ("dark", DARK)):
            self.assertIn(doc["color"]["surface"]["$value"]["hex"], text, mode)


class Excerpts(unittest.TestCase):
    def test_an_excerpt_is_json_whose_tokens_are_those_of_the_file(self):
        picks = [("color", ["paper", "ink"]), ("space", ["gap"])]
        got = json.loads(dp.excerpt(PAPER, picks))
        self.assertEqual(got["color"]["paper"], PAPER["color"]["paper"])
        self.assertEqual(got["color"]["$type"], PAPER["color"]["$type"])
        self.assertEqual(got["space"]["gap"], PAPER["space"]["gap"])

    def test_a_nested_token_is_picked_by_its_dotted_name(self):
        got = json.loads(dp.excerpt(COFFEE, [("tile", ["checked.bg_color"])]))
        self.assertEqual(got["tile"]["checked.bg_color"], COFFEE["tile"]["checked"]["bg_color"])

    def test_every_region_of_json_parses(self):
        for name, text in dp.regions().items():
            if name.endswith("-json") and name != "change-json":
                body = re.sub(r"<[^>]+>", "", text.split("<code>", 1)[1].rsplit("</code>", 1)[0])
                json.loads(__import__("html").unescape(body))


class OneChange(unittest.TestCase):
    def test_changing_one_token_changes_exactly_the_elements_that_name_it(self):
        after = dp.with_token(DARK, dp.CHANGED_TOKEN, dp.CHANGED_TO)
        before_svg, after_svg = dp.scene(DARK, "x"), dp.scene(after, "x")
        elements = re.findall(r"<(?:rect|circle|text)[^>]*>", before_svg)
        changed = [e for e in elements if f'data-token="{dp.CHANGED_TOKEN}"' in e]
        self.assertGreaterEqual(len(changed), 3)  # a tile, the button and the ring: more than one place
        old = dp.hex_of(dp.value(DARK, dp.CHANGED_TOKEN))
        self.assertEqual(before_svg.count(old), len([e for e in elements if old in e]))
        self.assertNotIn(old, after_svg)
        self.assertEqual(after_svg.count(dp.CHANGED_TO), before_svg.count(old))

    def test_the_other_tokens_do_not_move(self):
        after = dp.with_token(DARK, dp.CHANGED_TOKEN, dp.CHANGED_TO)
        for name in ("ground", "surface", "reading", "on-active"):
            h = dp.hex_of(dp.value(DARK, f"color.{name}"))
            self.assertEqual(dp.scene(DARK, "x").count(h), dp.scene(after, "x").count(h), name)

    def test_the_json_diff_shows_the_old_and_the_new_line(self):
        text = dp.change_json(DARK)
        self.assertIn("-   \"active\"", text)
        self.assertIn("+   \"active\"", text)
        self.assertIn(dp.CHANGED_TO, text)


class Page(unittest.TestCase):
    def test_the_page_is_what_the_token_files_say(self):
        self.assertEqual(dp.render(dp.PAGE.read_text(encoding="utf-8")), dp.PAGE.read_text(encoding="utf-8"))

    def test_a_region_the_page_lacks_stops_the_tool(self):
        with self.assertRaises(SystemExit):
            dp.render("<p>no regions</p>")

    def test_a_changed_token_file_changes_the_page(self):
        found = dp.regions()
        found["colour-visual"] = "changed"
        page = dp.PAGE.read_text(encoding="utf-8")
        self.assertNotEqual(dp.render(page, found), page)


if __name__ == "__main__":
    unittest.main()
