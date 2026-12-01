#!/usr/bin/env python3
"""What design tools do with a token file, read from files they wrote.

tests/design_tools/<tool>/ holds, for each tool, the file we put in (imported.json) and the file
the tool wrote back (tokens.json), as they are. The guide docs/design-tools.md says what each tool
keeps and what it breaks; every claim it makes about a tool is a test here, so a claim cannot
outlive its evidence.

Penpot: design.penpot.app, 2026-11-30, Tokens tab, Tools, Import (one JSON file), one colour edited
to a plain "#ff00aa", Tools, Export (single file).
"""
import copy
import json
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import dtcg_fix  # noqa: E402
PENPOT = ROOT / "tests" / "design_tools" / "penpot"

SET = "signal-day-for-penpot"  # Penpot names the set after the file it imported


def load(name):
    return json.loads((PENPOT / name).read_text())


def schema_violations(document):
    """What tools/check_tokens.py (the schemas of the standard) finds in a document, or skip: it needs jsonschema."""
    try:
        import check_tokens
        checkers = check_tokens.validators()
    except ModuleNotFoundError as missing:
        raise unittest.SkipTest(f"the schema check needs {missing.name}") from missing
    return check_tokens.file_violations(checkers, document, "design_tools")


def without_null_types(written):
    """The written file with the group members "$type" that Penpot wrote as tokens with no value removed."""
    clean = copy.deepcopy(written)
    for group in clean[SET]["day"].values():
        if isinstance(group, dict) and isinstance(group.get("$type"), dict):
            del group["$type"]
    return clean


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


    # ---- against the standard, and against CppReflectUI's reader ----

    def test_the_file_we_put_in_is_valid_2025_10(self):
        self.assertEqual(schema_violations(self.imported), [])

    def test_what_penpot_wrote_breaks_the_standard_in_two_ways(self):
        kinds = {v.kind for v in schema_violations(self.written)}
        self.assertEqual(kinds, {"group: type", "group: additionalProperties", "color $value: type"})

    def test_only_the_colour_typed_in_is_left_when_the_null_types_and_penpots_members_go(self):
        clean = without_null_types(self.written)
        self.assertEqual({v.kind for v in schema_violations(clean)}, {"group: additionalProperties",
                                                                      "color $value: type"})
        for member in ("$themes", "$metadata"):
            del clean[member]
        found = schema_violations(clean)
        self.assertEqual([(v.path, v.kind) for v in found],
                         [(f"{SET}.day.color.active.$value", "color $value: type")])

    def test_dtcg_fix_turns_the_hex_string_into_the_object_form_the_reader_takes(self):
        fixed = json.loads(dtcg_fix.fix((PENPOT / "tokens.json").read_text()))
        self.assertEqual(fixed[SET]["day"]["color"]["active"]["$value"],
                         {"hex": "#ff00aa", "colorSpace": "srgb", "components": [1, 0, 0.6667]})

    def test_the_whole_cycle_with_the_fix_leaves_the_standard_but_for_the_null_types(self):
        fixed = json.loads(dtcg_fix.fix((PENPOT / "tokens.json").read_text()))
        for member in ("$themes", "$metadata"):
            del fixed[member]
        self.assertEqual({v.kind for v in schema_violations(fixed)}, {"group: type"})

    def test_every_token_carries_its_own_type_after_the_trip(self):
        # The shape that survives: the type on each token, not once on a group.
        clean = without_null_types(self.written)
        for group in ("color", "size", "space", "radius", "stroke"):
            for name, token in clean[SET]["day"][group].items():
                self.assertEqual(token["$type"], self.day_in[group]["$type"], (group, name))


if __name__ == "__main__":
    unittest.main()
