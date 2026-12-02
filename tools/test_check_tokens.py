#!/usr/bin/env python3
"""Unit tests of tools/check_tokens.py: python3 tools/test_check_tokens.py"""

import copy
import json
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import check_tokens as gate  # noqa: E402

RED = {"colorSpace": "srgb", "components": [1, 0, 0], "hex": "#ff0000"}
CONFORMING = {"color": {"$type": "color", "red": {"$value": RED}}, "space": {"$type": "dimension", "gap": {"$value": {"value": 8, "unit": "px"}}}}
LEGACY = {"color": {"$type": "color", "red": {"$value": "#ff0000"}}}
RESOLVER = {"version": "2025.10", "resolutionOrder": [{"$ref": "tokens.json"}]}


class Gate(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.checkers = gate.validators()

    def found(self, document):
        return gate.file_violations(self.checkers, copy.deepcopy(document))


class PushDown(unittest.TestCase):
    def test_a_token_takes_the_type_of_its_group(self):
        doc = {"a": {"$type": "color", "b": {"c": {"$value": "x"}}}}
        gate.push_types(doc)
        self.assertEqual(doc["a"]["b"]["c"]["$type"], "color")

    def test_a_token_keeps_its_own_type_and_the_nearest_group_wins(self):
        doc = {"$type": "color", "a": {"$type": "number", "b": {"$value": 1}, "c": {"$type": "dimension", "$value": 1}}}
        gate.push_types(doc)
        self.assertEqual((doc["a"]["b"]["$type"], doc["a"]["c"]["$type"]), ("number", "dimension"))

    def test_a_root_token_takes_the_type_of_its_group(self):
        doc = {"a": {"$type": "number", "$root": {"$value": 1}}}
        gate.push_types(doc)
        self.assertEqual(doc["a"]["$root"]["$type"], "number")

    def test_a_typeless_token_stays_typeless(self):
        doc = {"a": {"b": {"$value": 1}}}
        gate.push_types(doc)
        self.assertNotIn("$type", doc["a"]["b"])


class Schema(Gate):
    def test_a_conforming_file_passes(self):
        self.assertEqual(self.found(CONFORMING), [])

    def test_a_type_from_the_group_is_checked(self):
        found = self.found(LEGACY)
        self.assertEqual([(v.path, v.kind) for v in found], [("color.red.$value", "color $value: type")])

    def test_a_member_of_a_composite_is_named(self):
        doc = {"t": {"$type": "border", "b": {"$value": {"color": RED, "width": "1px", "style": "solid"}}}}
        self.assertEqual([v.path for v in self.found(doc)], ["t.b.$value.width"])

    def test_a_missing_type_is_a_violation(self):
        self.assertTrue(self.found({"a": {"b": {"$value": 1}}}))

    def test_a_bad_group_property_is_a_violation(self):
        doc = copy.deepcopy(CONFORMING)
        doc["color"]["$description"] = 5
        self.assertEqual([v.path for v in self.found(doc)], ["color.$description"])

    def test_a_resolver_document_uses_the_resolver_schema(self):
        self.assertEqual(self.found(RESOLVER), [])
        self.assertTrue(self.found({"resolutionOrder": 5}))


class Exceptions(Gate):
    def violations(self, name, document):
        return {name: self.found(document)}

    def test_a_listed_violation_passes(self):
        self.assertEqual(gate.differences(self.violations("a.json", LEGACY), {"a.json": {"color $value: type": 1}}), [])

    def test_an_unlisted_violation_fails_and_names_the_token(self):
        out = gate.differences(self.violations("a.json", LEGACY), {})
        self.assertIn("1 new violation", out[0])
        self.assertIn("color.red.$value", out[1])

    def test_a_stale_exception_fails(self):
        out = gate.differences({"a.json": []}, {"a.json": {"color $value: type": 1}})
        self.assertIn("stale exception", out[0])

    def test_a_count_that_dropped_fails(self):
        out = gate.differences(self.violations("a.json", LEGACY), {"a.json": {"color $value: type": 2}})
        self.assertIn("stale exception", out[0])

    def test_counts_group_by_file_and_kind(self):
        found = {"a.json": self.found(LEGACY) * 2}
        self.assertEqual(gate.counts(found), {"a.json": {"color $value: type": 2}})


class Resolver(unittest.TestCase):
    """A resolver document names the files a project reads together (crui::tokens_over)."""

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.base = pathlib.Path(self.dir.name).resolve()
        color = {"$type": "color", "$value": {"hex": "#000000", "colorSpace": "srgb", "components": [0, 0, 0]}}
        self.write("day.json", {"color": {"muted": color, "ground": color}})
        self.write("dark.json", {"color": {"muted": color, "ground": color}})
        self.write("tokens.json", {"tile": {"bg_color": {"$type": "color", "$value": "{color.ground}"}},
                                   "color": {"muted": color}})
        self.resolver = {
            "version": "2025.10",
            "modifiers": {"mode": {"contexts": {"day": [{"$ref": "day.json"}], "dark": [{"$ref": "dark.json"}]},
                                   "default": "day"}},
            "sets": {"project": {"sources": [{"$ref": "tokens.json"}]}},
            "resolutionOrder": [{"$ref": "#/modifiers/mode"}, {"$ref": "#/sets/project"}]}

    def tearDown(self):
        self.dir.cleanup()

    def write(self, name, document):
        (self.base / name).write_text(json.dumps(document))

    def test_each_context_is_one_ordered_list(self):
        files = gate.resolver_files.permutations(self.resolver, self.base / "tokens.resolver.json")
        self.assertEqual([[f.name for f in order] for order in files],
                         [["day.json", "tokens.json"], ["dark.json", "tokens.json"]])

    def test_the_last_file_is_looked_up_first(self):
        scopes = gate.resolver_files.scopes({self.base / "r.json": self.resolver})
        self.assertEqual([[f.name for f in order] for order in scopes[self.base / "day.json"]],
                         [["tokens.json", "day.json"]])

    def test_a_file_that_is_not_there_is_a_violation(self):
        self.resolver["sets"]["project"]["sources"].append({"$ref": "gone.json"})
        found = gate.resolver_violations(gate.validators()["resolver"], self.resolver, self.base / "r.json")
        self.assertEqual([v.kind for v in found], ["resolver: missing file"])

    def test_cppreflectui_signal_names_the_files_of_this_checkout(self):
        self.resolver["modifiers"]["mode"]["contexts"]["day"] = [{"$ref": "cppreflectui/signal/day.json"}]
        files = gate.resolver_files.permutations(self.resolver, self.base / "r.json")
        self.assertEqual(files[0][0], gate.resolver_files.SIGNAL_DIR / "day.json")
        self.assertTrue(files[0][0].is_file())

    def test_a_copy_beside_the_resolver_wins_over_the_checkout(self):
        (self.base / "cppreflectui" / "signal").mkdir(parents=True)
        self.write("cppreflectui/signal/day.json", {})
        self.resolver["modifiers"]["mode"]["contexts"]["day"] = [{"$ref": "cppreflectui/signal/day.json"}]
        files = gate.resolver_files.permutations(self.resolver, self.base / "r.json")
        self.assertEqual(files[0][0], self.base / "cppreflectui" / "signal" / "day.json")

    def test_a_path_in_two_files_is_a_warning_that_names_both(self):
        lines = gate.shadowed({self.base / "r.json": self.resolver})
        self.assertEqual(len(lines), 2)  # color.muted, once in each mode
        self.assertIn("color.muted", lines[0])
        self.assertIn("the later wins", lines[0])


class Repository(unittest.TestCase):
    def test_the_repository_passes_the_gate(self):
        self.assertEqual(gate.main([]), 0)


if __name__ == "__main__":
    unittest.main()
