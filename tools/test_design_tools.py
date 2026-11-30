#!/usr/bin/env python3
"""What design tools do with a token file, read from files they wrote.

tests/design_tools/<tool>/ holds, for each tool, the file we put in (imported.json) and the file
the tool wrote back (tokens.json), as they are. The guide docs/design-tools.md says what each tool
keeps and what it breaks; every claim it makes about a tool is a test here, so a claim cannot
outlive its evidence.

Penpot: design.penpot.app, 2026-11-30, Tokens tab, Tools, Import (one JSON file), one colour edited
to a plain "#ff00aa", Tools, Export (single file).
"""
import json
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
PENPOT = ROOT / "tests" / "design_tools" / "penpot"

SET = "signal-day-for-penpot"  # Penpot names the set after the file it imported


def load(name):
    return json.loads((PENPOT / name).read_text())


class PenpotTest(unittest.TestCase):
    def setUp(self):
        self.imported = load("imported.json")
        self.written = load("tokens.json")
        self.day_in = self.imported["day"]
        self.day_out = self.written[SET]["day"]

    def test_the_file_name_becomes_the_set_and_the_wrapper_stays_inside_it(self):
        self.assertEqual(list(self.imported), ["day"])
        self.assertEqual(list(self.written)[0], SET)
        self.assertIn("color", self.day_out)

    def test_the_colour_and_dimension_objects_of_2025_10_survive(self):
        for group, name in (("color", "ground"), ("color", "surface"), ("size", "target"), ("space", "4")):
            self.assertEqual(self.day_out[group][name]["$value"], self.day_in[group][name]["$value"], (group, name))

    def test_a_colour_typed_in_as_hex_is_written_as_that_string(self):
        self.assertEqual(self.day_out["color"]["active"]["$value"], "#ff00aa")
        self.assertIsInstance(self.day_in["color"]["active"]["$value"], dict)

    def test_every_token_gets_its_own_type_and_an_empty_description(self):
        for group in ("color", "size", "space", "radius", "stroke"):
            for name, token in self.day_out[group].items():
                if name == "$type":
                    continue
                self.assertIn("$type", token, (group, name))
                self.assertEqual(token["$description"], "", (group, name))

    def test_the_type_of_a_group_comes_back_as_a_token_with_no_value(self):
        # Signal writes "$type": "color" once on a group. Penpot reads that as a token named $type
        # and writes it back with "$value": null, which Design Tokens Format 2025.10 does not allow.
        broken = [group for group in ("color", "size", "space", "radius", "stroke")
                  if isinstance(self.day_out[group].get("$type"), dict)
                  and self.day_out[group]["$type"].get("$value", 0) is None]
        self.assertEqual(sorted(broken), ["color", "radius", "size", "space", "stroke"])

    def test_the_file_carries_penpots_own_members(self):
        self.assertIn("$themes", self.written)
        self.assertEqual(self.written["$metadata"]["tokenSetOrder"], [SET])


if __name__ == "__main__":
    unittest.main()
