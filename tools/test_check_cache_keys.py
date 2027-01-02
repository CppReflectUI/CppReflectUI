#!/usr/bin/env python3
"""Tests of tools/check_cache_keys.py. Run: python3 tools/test_check_cache_keys.py"""

import contextlib
import io
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import check_cache_keys as keys  # noqa: E402

PRESETS = ["host-v96", "host-v96-asan", "host-v10"]
WORKFLOW = """
      - uses: ./.github/actions/setup
        with:
          cache-key: ${{ matrix.preset }}
      - uses: ./.github/actions/setup
        with:
          cache-key: host-v96-coverage
      - uses: ./.github/actions/setup
        with:
          cache-key: mutation-${{ matrix.name }}
"""
SHARDS = ["look-1of2", "look-2of2", "detail-watch"]
ONE_DASH = ("ccache-${{ inputs.cache-key }}-${{ github.sha }}", "ccache-${{ inputs.cache-key }}-")
TWO_DASHES = ("ccache-${{ inputs.cache-key }}--${{ github.sha }}", "ccache-${{ inputs.cache-key }}--")


class Names(unittest.TestCase):
    def test_a_name_from_a_matrix_stands_for_every_preset_or_every_shard(self):
        names = keys.names_of([WORKFLOW], PRESETS, SHARDS)
        self.assertEqual(names, {"host-v96", "host-v96-asan", "host-v10", "host-v96-coverage",
                                 "mutation-look-1of2", "mutation-look-2of2", "mutation-detail-watch"})

    def test_the_shards_of_the_repository_are_those_of_its_headers(self):
        shards = keys.shards_of(keys.ROOT)
        self.assertIn("detail-watch", shards)
        self.assertRegex(" ".join(shards), r"-1of\d")

    def test_a_workflow_with_no_cache_has_no_name(self):
        self.assertEqual(keys.names_of(["jobs:\n  build:\n    runs-on: ubuntu-latest\n"], PRESETS, SHARDS), set())


class Taken(unittest.TestCase):
    def test_one_dash_gives_a_preset_the_cache_of_one_whose_name_begins_with_its_own(self):
        pairs = keys.taken(*ONE_DASH, {"host-v96", "host-v96-asan", "host-v96-coverage", "host-v10"})
        self.assertEqual(pairs, [("host-v96", "host-v96-asan"), ("host-v96", "host-v96-coverage")])

    def test_two_dashes_give_every_name_its_own_cache(self):
        self.assertEqual(keys.taken(*TWO_DASHES, keys.names_of([WORKFLOW], PRESETS, SHARDS)), [])

    def test_a_name_takes_no_cache_of_its_own_name(self):
        self.assertEqual(keys.taken(*ONE_DASH, {"host-v96"}), [])

    def test_a_key_that_ends_where_the_other_is_asked_for_is_not_taken(self):
        # "ccache-host-v96--" is asked for; the key of "host-v9" holds "ccache-host-v9--" and a commit.
        self.assertEqual(keys.taken(*TWO_DASHES, {"host-v9", "host-v96"}), [])


class Action(unittest.TestCase):
    def test_the_value_of_a_line_is_read_without_its_spaces(self):
        self.assertEqual(keys.line_of("  with:\n    key:  a-${{ github.sha }}  \n    restore-keys: a-\n", "key"),
                         "a-${{ github.sha }}")

    def test_restore_keys_is_not_read_as_key(self):
        self.assertEqual(keys.line_of("    key: a\n    restore-keys: b\n", "restore-keys"), "b")

    def test_an_action_with_two_keys_is_refused(self):
        with self.assertRaises(ValueError):
            keys.line_of("    key: a\n    key: b\n", "key")

    def test_an_action_with_no_key_is_refused(self):
        with self.assertRaises(ValueError):
            keys.line_of("    path: .ccache\n", "key")


class Repository(unittest.TestCase):
    def test_no_job_of_this_repository_takes_the_cache_of_another(self):
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            self.assertEqual(keys.main(), 0, said.getvalue())
        self.assertIn(" 0 that take another's", said.getvalue())


if __name__ == "__main__":
    unittest.main()
