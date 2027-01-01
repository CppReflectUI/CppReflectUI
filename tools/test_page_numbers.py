#!/usr/bin/env python3
"""Tests of tools/page_numbers.py. Run: python3 tools/test_page_numbers.py"""

import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import page_numbers as nb  # noqa: E402

NUMBERS = {"arm_m4": {"cppreflectui": {"date": "2026-11-27", "text": 279364, "heap_task": 128}, "c_baseline": None}}

# What tools/arm-run.sh printed, as the log of the job shows it: each line after a prefix.
LOG = """arm\tBuild\t2026-11-27T23:09:14.95Z CppReflectUI on Cortex-M4
arm\tBuild\t2026-11-27T23:09:14.95Z screen: 988 bytes of LVGL's heap
arm\tBuild\t2026-11-27T23:09:14.95Z task:   128 bytes of LVGL's heap
arm\tBuild\t2026-11-27T23:09:14.95Z    text\t   data\t    bss\t    dec\t    hex\tfilename
arm\tBuild\t2026-11-27T23:09:14.95Z  279364\t   4224\t  73016\t 356604\t  570fc\tbuild/arm-m4/examples/mcu/slice.elf
arm\tBuild\t2026-11-27T23:09:14.95Z ok
"""


class Count(unittest.TestCase):
    def test_more_than_stays_below_the_count(self):
        self.assertEqual(nb.more_than(383), 350)
        self.assertEqual(nb.more_than(351), 350)

    def test_a_count_on_the_step_is_not_more_than_itself(self):
        self.assertEqual(nb.more_than(350), 300)

    def test_the_parser_finds_every_registered_test(self):
        self.assertGreater(nb.compile_fail_count(), 0)


def write(root: pathlib.Path, path: str, text: str) -> None:
    (root / path).parent.mkdir(parents=True, exist_ok=True)
    (root / path).write_text(text, encoding="utf-8")


class Counted(unittest.TestCase):
    """The keys counted in the repository: a small one in a temporary directory."""

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        root = self.root = pathlib.Path(self.dir.name)
        write(root, "tests/a.cpp", "")
        write(root, "tests/b.cpp", "")
        write(root, "tests/fail/c.cpp", "")
        write(root, "tests/ref/a.png", "")
        write(root, "tests/ref/a_err.png", "")  # what a failed comparison leaves; not a reference
        write(root, "tools/metrics/probes.json",
              '{"probes": [{"id": "a", "kind": "compile"}, {"id": "b", "kind": "compile"}, {"id": "s", "kind": "stack"}]}')
        write(root, "CMakePresets.json", '{"configurePresets": [{"name": "base", "hidden": true}, {"name": "host-v96"},'
                                         ' {"name": "host-v96-asan"}, {"name": "arm-m4"}]}')
        write(root, ".github/workflows/ci.yml", "preset: [host-v96-asan]\n# arm-m4 runs at night\nrun: x  # not host-v96\n")
        write(root, ".github/workflows/nightly.yml", "cmake --preset host-v96\ncmake --preset arm-m4\n")
        write(root, "docs/migration/coverage.json", '{"frameworks": [{"id": "qt", "rows": '
                                                   '[{"status": "works"}, {"status": "partial"}, {"status": "works"}]}]}')

    def tearDown(self):
        self.dir.cleanup()

    def test_test_sources_are_rounded_so_that_one_more_file_changes_nothing(self):
        self.assertEqual(nb.counted("count.test_sources_more_than", self.root), 0)  # 2 files
        for i in range(3, 27):
            write(self.root, f"tests/t{i}.cpp", "")  # 26 files
        self.assertEqual(nb.counted("count.test_sources_more_than", self.root), 25)
        write(self.root, "tests/t27.cpp", "")  # 27 files: the page is the same
        self.assertEqual(nb.counted("count.test_sources_more_than", self.root), 25)

    def test_reference_pictures_and_compile_probes(self):
        self.assertEqual(nb.counted("count.reference_pictures", self.root), 1)
        self.assertEqual(nb.counted("count.cost_probes", self.root), 2)

    def test_a_preset_counts_whole_and_not_in_a_comment(self):
        self.assertEqual(nb.counted("count.presets_push", self.root), 1)
        self.assertEqual(nb.counted("count.presets_nightly", self.root), 2)

    def test_presets_are_those_that_are_not_hidden(self):
        self.assertEqual(nb.counted("count.presets", self.root), 3)

    def test_fuzz_targets_are_the_sources_without_the_replay_main(self):
        for name in ("a.cpp", "b.cpp", "replay_main.cpp", "prev_loc.c", "afl.sh", "corpus/a/input.cpp"):
            write(self.root, f"fuzz/{name}", "")
        self.assertEqual(nb.counted("count.fuzz_targets", self.root), 2)

    def test_migration_counts_the_concepts_that_work(self):
        self.assertEqual(nb.counted("migration.qt.works", self.root), 2)
        self.assertEqual(nb.counted("migration.qt.concepts", self.root), 3)

    def test_watch_screens_are_the_declared_pages(self):
        write(self.root, "examples/watch/screens/pages.hpp",
              "extern const crui::page face_page;\n// extern const crui::page not_one;\n"
              "extern const crui::page map_page;\n")
        self.assertEqual(nb.counted("count.watch_screens", self.root), 2)

    def test_watch_scenarios_are_those_of_the_features_file(self):
        write(self.root, "examples/watch/features.json",
              '{"features": [], "scenarios": [{"name": "face_torch"}, {"name": "map_drag"}, {"name": "wifi_off"}]}')
        self.assertEqual(nb.counted("count.watch_scenarios", self.root), 3)

    def test_an_unknown_counted_key_has_no_value(self):
        for key in ("count.examples", "migration.qt.planned", "migration.flutter.works"):
            with self.assertRaisesRegex(KeyError, "no such number"):
                nb.counted(key, self.root)

    def test_a_measured_key_is_not_counted(self):
        self.assertIsNone(nb.counted("set_stack.bytes", self.root))

    def test_the_repository_counts(self):
        self.assertGreater(int(nb.value_of("count.test_sources_more_than", NUMBERS, 383)), 0)


class Values(unittest.TestCase):
    def test_bytes_have_a_comma_for_thousands(self):
        self.assertEqual(nb.value_of("arm_m4.cppreflectui.text", NUMBERS, 383), "279,364")
        self.assertEqual(nb.value_of("arm_m4.cppreflectui.heap_task", NUMBERS, 383), "128")

    def test_a_date_is_written_as_it_is(self):
        self.assertEqual(nb.value_of("arm_m4.cppreflectui.date", NUMBERS, 383), "2026-11-27")

    def test_the_count_is_rounded(self):
        self.assertEqual(nb.value_of("compile_fail.more_than", NUMBERS, 383), "350")

    def test_a_key_can_ask_for_its_decimals(self):
        numbers = {"measured": {"core_g": 9.563, "date": "2026-12-02"}}
        self.assertEqual(nb.value_of("measured.core_g|1", numbers, 383), "9.6")
        self.assertEqual(nb.value_of("measured.core_g|2", numbers, 383), "9.56")
        self.assertEqual(nb.value_of("measured.core_g", numbers, 383), "9.563")
        with self.assertRaisesRegex(KeyError, "cannot round"):
            nb.value_of("measured.date|1", numbers, 383)

    def test_the_rules_data_is_a_page_of_numbers(self):
        self.assertIn(nb.ROOT / "docs" / "reference" / "rules.json", nb.pages())

    def test_a_program_not_measured_yet_has_no_value(self):
        with self.assertRaisesRegex(KeyError, "not measured yet"):
            nb.value_of("arm_m4.c_baseline.text", NUMBERS, 383)

    def test_an_unknown_key_has_no_value(self):
        with self.assertRaisesRegex(KeyError, "no such number"):
            nb.value_of("arm_m4.cppreflectui.rodata", NUMBERS, 383)

    def test_a_group_is_no_number(self):
        with self.assertRaisesRegex(KeyError, "a group"):
            nb.value_of("arm_m4.cppreflectui", NUMBERS, 383)


class Render(unittest.TestCase):
    def test_a_stale_number_is_written_again(self):
        text = "Code: <!-- number: arm_m4.cppreflectui.text -->269 KB<!-- /number -->."
        self.assertEqual(nb.render(text, NUMBERS, 383),
                         ("Code: <!-- number: arm_m4.cppreflectui.text -->279,364<!-- /number -->.", []))

    def test_text_outside_the_markers_stays(self):
        text = "More than <!-- number: compile_fail.more_than -->340<!-- /number --> tests, 298 of them old."
        self.assertEqual(nb.render(text, NUMBERS, 383)[0],
                         "More than <!-- number: compile_fail.more_than -->350<!-- /number --> tests, 298 of them old.")

    def test_a_key_without_a_value_is_reported_and_kept(self):
        text = "<!-- number: arm_m4.c_baseline.text -->?<!-- /number -->"
        self.assertEqual(nb.render(text, NUMBERS, 383), (text, ["arm_m4.c_baseline.text: not measured yet"]))


class Pages(unittest.TestCase):
    def test_check_reports_a_page_and_write_fixes_it(self):
        with tempfile.TemporaryDirectory() as folder:
            page = pathlib.Path(folder) / "page.md"
            page.write_text("<!-- number: compile_fail.more_than -->1<!-- /number -->\n")
            old_root, nb.ROOT = nb.ROOT, pathlib.Path(folder)
            try:
                self.assertEqual(len(nb.page_problems([page], NUMBERS, 383, fix=False)), 1)
                self.assertEqual(nb.page_problems([page], NUMBERS, 383, fix=True), [])
                self.assertEqual(nb.page_problems([page], NUMBERS, 383, fix=False), [])
            finally:
                nb.ROOT = old_root
            self.assertIn("-->350<!--", page.read_text())

    def test_the_pages_leave_out_research_and_the_rendered_docs(self):
        names = [p.relative_to(nb.ROOT).as_posix() for p in nb.pages()]
        self.assertIn("README.md", names)
        self.assertIn("docs/targets.md", names)
        self.assertIn("site/status.html", names)
        self.assertFalse([n for n in names if n.startswith(("docs/research/", "site/docs/"))])


class ArmLog(unittest.TestCase):
    def test_the_sizes_and_the_heap_are_read_from_the_log(self):
        self.assertEqual(nb.parse_arm(LOG), {"text": 279364, "data": 4224, "bss": 73016,
                                             "heap_screen": 988, "heap_task": 128})

    def test_each_program_has_the_heap_printed_before_its_own_size(self):
        # tools/arm-run.sh runs the slice, then the plain C program: the heap lines of the C program
        # come last in the log, and are not the slice's.
        both = LOG + LOG.replace("CppReflectUI on", "plain LVGL C on").replace("988", "964").replace(
            "128 bytes", "36 bytes").replace("279364\t   4224", "244288\t    184").replace("slice.elf", "slice_c.elf")
        self.assertEqual(nb.parse_arm(both)["heap_screen"], 988)
        self.assertEqual(nb.parse_arm(both)["heap_task"], 128)
        self.assertEqual(nb.parse_arm(both, "slice_c.elf"), {"text": 244288, "data": 184, "bss": 73016,
                                                              "heap_screen": 964, "heap_task": 36})

    def test_another_elf_is_named(self):
        with self.assertRaisesRegex(ValueError, "baseline.elf"):
            nb.parse_arm(LOG, "baseline.elf")

    def test_a_log_without_the_heap_fails(self):
        with self.assertRaises(ValueError):
            nb.parse_arm(LOG.replace("task:", "tasks:"))


if __name__ == "__main__":
    unittest.main()
