#!/usr/bin/env python3
"""Tests of tools/page_numbers.py. Run: python3 tools/test_page_numbers.py"""

import json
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

    def test_watch_features_and_their_cases_are_those_of_the_features_file(self):
        write(self.root, "examples/watch/features.json",
              '{"features": [{"id": "face", "cases": [{"id": "face.time"}, {"id": "face.torch"}]},'
              ' {"id": "map", "cases": [{"id": "map.drag"}]}], "scenarios": []}')
        self.assertEqual(nb.counted("count.watch_features", self.root), 2)
        self.assertEqual(nb.counted("count.watch_cases", self.root), 3)

    def test_watch_apps_are_the_enumerators_of_the_launcher(self):
        write(self.root, "examples/watch/screens/apps.hpp",
              "enum other : int { one, two };\nenum app : int {\n  alerts,\n  map,  // not_one\n  music\n};\n"
              "inline constexpr int first_choice = map;\n")
        self.assertEqual(nb.counted("count.watch_apps", self.root), 3)

    def test_a_launcher_without_its_list_has_no_count(self):
        write(self.root, "examples/watch/screens/apps.hpp", "enum class app { alerts };\n")
        with self.assertRaisesRegex(KeyError, "no `enum app : int`"):
            nb.counted("count.watch_apps", self.root)

    def test_watch_tokens_are_the_values_of_its_token_file(self):
        write(self.root, "examples/watch/design/tokens.json", json.dumps({
            "$description": "the watch", "space": {"$type": "dimension", "1": {"$value": {"value": 4, "unit": "px"}},
                                                    "2": {"$value": "{space.1}", "$description": "twice"}},
            "tile": {"radius": {"$value": "{space.1}"}, "pressed": {"bg_opa": {"$value": 1}},
                     "$extensions": {"io.github.cppreflectui": {"layout": "flex"}}},
            "ring": {"$root": {"$value": 1}, "wide": {"$value": 2}}}))
        self.assertEqual(nb.counted("count.watch_tokens", self.root), 6)

    def test_the_exceptions_of_the_watch_are_counted_in_its_own_sources(self):
        write(self.root, "examples/watch/screens/agenda.cpp",
              "crui::style({.transform_rotation = crui::raw(-90 * deg)}) | crui::contrast_unchecked<\"why\">\n")
        write(self.root, "examples/watch/design/design.hpp",
              "inline constexpr auto small_key = crui::touch_unchecked<\"why\">;\nauto draw(type);\n")
        write(self.root, "examples/watch/tests/tiles.cpp", "crui::raw(1 * px) crui::touch_unchecked<\"a test\">\n")
        write(self.root, "examples/watch/scenarios/stage.cpp", "crui::raw(2 * px)\n")
        write(self.root, "examples/other/main.cpp", "crui::raw(3 * px)\n")
        self.assertEqual(nb.counted("count.watch_raw_values", self.root), 1)
        self.assertEqual(nb.counted("count.watch_unchecked", self.root), 2)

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


def run_document(started, scenarios, form="cppreflectui.run"):
    return json.dumps({"format": form, "version": 1, "commit": "abc1234", "changed_files": False,
                       "place": "a_board", "started": started, "scenarios": scenarios})


def entry(name, verdict="passed", held=0, way=""):
    return {"name": name, "title": name, "way": way, "verdict": verdict, "held": held, "failed": 0}


class Proof(unittest.TestCase):
    """The keys counted from the run documents of a board: a program of four scenarios, three of them
    for a board."""

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.dir.name)
        self.features, self.runs = nb.PROOFS["watch"]
        write(self.root, self.features, json.dumps({"features": [], "scenarios": [
            {"name": "face", "board": True}, {"name": "map", "board": True}, {"name": "torch", "board": True},
            {"name": "kept", "board": False}]}))

    def tearDown(self):
        self.dir.cleanup()

    def run_of(self, file, started, scenarios, form="cppreflectui.run"):
        write(self.root, f"{self.runs}/{file}", run_document(started, scenarios, form))

    def value(self, what):
        return nb.counted(f"proof.watch.{what}", self.root)

    def test_the_scenarios_are_those_the_features_file_runs_on_a_board(self):
        self.run_of("run-1.json", "2026-12-28T10:00:00Z", [entry("face", held=3)])
        self.assertEqual(self.value("scenarios"), 3)

    def test_a_scenario_counts_with_what_held_in_its_run(self):
        self.run_of("run-1.json", "2026-12-28T10:00:00Z", [entry("face", held=3), entry("map", held=5)])
        self.assertEqual((self.value("passed"), self.value("expectations")), (2, 8))

    def test_the_newest_run_of_a_scenario_counts(self):
        self.run_of("run-b.json", "2026-12-30T10:00:00Z", [entry("face", "failed", held=1)])
        self.run_of("run-a.json", "2026-12-28T10:00:00Z", [entry("face", held=3), entry("map", held=5)])
        self.assertEqual((self.value("passed"), self.value("expectations")), (1, 5))
        self.assertEqual(self.value("newest"), "2026-12-30")

    def test_a_scenario_run_again_in_its_document_began_when_it_says(self):
        again = entry("face", "failed", held=1) | {"started": "2026-12-29T09:00:00Z"}
        self.run_of("run-a.json", "2026-12-28T10:00:00Z", [again, entry("map", held=5)])
        self.run_of("run-b.json", "2026-12-28T12:00:00Z", [entry("face", held=3)])
        self.assertEqual((self.value("passed"), self.value("expectations")), (1, 5))
        self.assertEqual(self.value("newest"), "2026-12-29")

    def test_a_run_of_part_of_the_scenarios_leaves_the_others_as_they_were(self):
        self.run_of("run-a.json", "2026-12-28T10:00:00Z", [entry("face", held=3), entry("map", held=5)])
        self.run_of("run-b.json", "2026-12-30T10:00:00Z", [entry("map", held=6)])
        self.assertEqual((self.value("passed"), self.value("expectations")), (2, 9))

    def test_a_skipped_scenario_and_one_run_another_way_do_not_count(self):
        self.run_of("run-a.json", "2026-12-28T10:00:00Z", [entry("face", held=3), entry("map", held=5)])
        self.run_of("run-b.json", "2026-12-30T10:00:00Z",
                    [entry("face", "skipped"), entry("map", "failed", way="at a frame of 33 ms")])
        self.assertEqual((self.value("passed"), self.value("expectations")), (2, 8))

    def test_a_scenario_of_the_desk_alone_does_not_count(self):
        self.run_of("run-a.json", "2026-12-28T10:00:00Z", [entry("kept", held=9), entry("face", held=3)])
        self.assertEqual((self.value("passed"), self.value("expectations")), (1, 3))

    def test_a_file_that_is_no_run_document_is_passed_over(self):
        self.run_of("run-a.json", "2026-12-28T10:00:00Z", [entry("face", held=3)])
        self.run_of("hand.json", "2026-12-31T10:00:00Z", [entry("face", "failed")], form="cppreflectui.hand-checks")
        write(self.root, f"{self.runs}/README.md", "no document")
        self.assertEqual((self.value("passed"), self.value("newest")), (1, "2026-12-28"))

    def test_a_board_with_no_run_has_counts_and_no_day(self):
        self.assertEqual((self.value("scenarios"), self.value("passed"), self.value("expectations")), (3, 0, 0))
        with self.assertRaisesRegex(KeyError, "no run on record"):
            self.value("newest")

    def test_an_unknown_program_or_value_is_no_number(self):
        for key in ("proof.coffee.passed", "proof.watch.failed"):
            with self.assertRaisesRegex(KeyError, "no such number"):
                nb.counted(key, self.root)

    def test_a_page_shows_a_day_as_it_is(self):
        self.assertRegex(nb.value_of("proof.watch.newest", NUMBERS, 0), r"^\d{4}-\d{2}-\d{2}$")

    def test_the_repository_has_runs_of_its_board_on_record(self):
        self.assertGreater(nb.counted("proof.watch.passed"), 0)
        self.assertLessEqual(nb.counted("proof.watch.passed"), nb.counted("proof.watch.scenarios"))


def night(date, sizes, commit="0123456789abcdef"):
    rows = [{"kind": "size", "probe": probe, "value": value} for probe, value in sizes.items()]
    return json.dumps({"commit": commit, "date": date, "rows": [{"kind": "compile", "probe": "smoke", "value": 1}, *rows],
                       "run": f"https://example.org/runs/{date}", "verdicts": {}})


WATCH = {"esp32s3_flash": 2773885, "esp32s3_ram": 193884, "esp32s3_psram": 3323864}


class WatchImage(unittest.TestCase):
    def test_the_sizes_are_those_of_the_newest_night(self):
        older = night("2026-12-30", WATCH | {"esp32s3_flash": 2700000})
        self.assertEqual(nb.watch_image(older + "\n" + night("2026-12-31", WATCH) + "\n\n"),
                         {"date": "2026-12-31", "commit": "0123456", "run": "https://example.org/runs/2026-12-31",
                          "flash": 2773885, "ram": 193884, "psram": 3323864})

    def test_a_night_that_lacks_a_size_is_passed_over(self):
        without_ram = {probe: value for probe, value in WATCH.items() if probe != "esp32s3_ram"}
        history = night("2026-12-30", WATCH) + "\n" + night("2026-12-31", without_ram) + "\n"
        self.assertEqual(nb.watch_image(history)["date"], "2026-12-30")

    def test_a_history_without_the_sizes_fails(self):
        with self.assertRaisesRegex(ValueError, "esp32s3_flash"):
            nb.watch_image(night("2026-12-31", {}) + "\n")

    def test_the_file_holds_an_image_with_every_size(self):
        numbers = json.loads(nb.NUMBERS.read_text(encoding="utf-8"))
        self.assertLessEqual(set(nb.WATCH_SIZES.values()) | {"date", "commit", "run"}, set(numbers["watch"]["image"]))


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
