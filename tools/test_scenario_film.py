#!/usr/bin/env python3
"""Tests of tools/scenario_film.py. No test here needs ffmpeg: the calls are checked as lists of words."""
import contextlib
import io
import json
import os
import sys
import tempfile
import unittest
from types import SimpleNamespace

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scenario_film as film  # noqa: E402

RUN = {"commit": "6f9b21d8", "place": "esp32s3_amoled_175", "started": "2026-12-28T00:41:10Z", "scenarios": [
    {"name": "launcher_choice", "title": "An application comes to the centre", "seconds": {"from": 4.0, "to": 20.5}},
    {"name": "launcher_pull", "title": "A pull of the grid", "seconds": {"from": 20.5, "to": 33.0}},
    {"name": "launcher_flick", "title": "A flick of the grid", "verdict": "skipped", "seconds": {"from": 20.5, "to": 20.5}},
    {"name": "launcher_tap", "title": "A tap", "verdict": "held"},  # read from a log: it says no seconds
    {"name": "", "title": "the journeys", "seconds": {"from": 33.0, "to": 34.0}}]}
RUN_ZERO = film.seconds_of(RUN["started"])


class Moments(unittest.TestCase):
    def test_a_moment_is_a_number_or_utc(self):
        self.assertEqual(film.seconds_of("12.5"), 12.5)
        self.assertEqual(film.seconds_of("1970-01-01T00:01:00Z"), 60.0)
        with self.assertRaises(ValueError):
            film.seconds_of("yesterday")

    def test_a_film_began_its_length_before_it_ended(self):
        self.assertEqual(film.began(None, "200.5", 139.25), 61.25)
        self.assertEqual(film.began("60", None, None), 60.0)
        self.assertEqual(film.began("60", "200.5", 139.25), 61.25)  # with both, the end is taken
        with self.assertRaisesRegex(ValueError, "length is not known"):
            film.began(None, "200.5", None)
        with self.assertRaisesRegex(ValueError, "--film-ended or --film-started"):
            film.began(None, None, 139.25)


class Cuts(unittest.TestCase):
    def test_a_scenario_is_cut_where_the_film_shows_it_with_a_margin(self):
        found = film.cuts(RUN, RUN_ZERO - 3.0, margin=1.5)  # the film began 3 s before the run was read
        self.assertEqual([(c.name, c.start, c.length) for c in found],
                         [("launcher_choice", 5.5, 19.5), ("launcher_pull", 22.0, 15.5)])
        self.assertEqual(found[0].title, "An application comes to the centre")

    def test_a_part_stays_inside_the_film(self):
        found = film.cuts(RUN, RUN_ZERO + 5.0, margin=1.5, film_length=20.0)  # the film began 5 s into the run
        self.assertEqual([(c.name, c.start, c.length) for c in found],
                         [("launcher_choice", 0.0, 17.0), ("launcher_pull", 14.0, 6.0)])

    def test_a_scenario_outside_the_film_gets_no_part(self):
        self.assertEqual(film.cuts(RUN, RUN_ZERO + 100.0), [])
        self.assertEqual([c.name for c in film.cuts(RUN, RUN_ZERO, film_length=10.0)], ["launcher_choice"])

    def test_a_name_that_is_a_path_gets_no_part(self):
        seconds = {"from": 1.0, "to": 2.0}
        run = {"started": RUN["started"], "scenarios": [
            {"name": "../outside", "title": "up", "seconds": seconds},
            {"name": "/tmp/anywhere", "title": "absolute", "seconds": seconds},
            {"name": "a/b", "title": "below", "seconds": seconds},
            {"name": "launcher_pull", "title": "A pull", "seconds": seconds}]}
        self.assertEqual([c.name for c in film.cuts(run, RUN_ZERO)], ["launcher_pull"])
        self.assertEqual(film.not_names(run), ["../outside", "/tmp/anywhere", "a/b"])
        self.assertEqual(film.not_names(RUN), [])

    def test_the_call_cuts_by_time_and_encodes_again(self):
        words = film.command("board.mp4", film.Cut("launcher_pull", "A pull", 22.0, 15.5), "out/launcher_pull.mp4")
        self.assertEqual(words[:2], ["ffmpeg", "-y"])
        self.assertEqual(words[words.index("-ss") + 1], "22.000")
        self.assertLess(words.index("-ss"), words.index("-i"))  # before the input: the cut is by time, not by frame
        self.assertEqual(words[words.index("-t") + 1], "15.500")
        self.assertEqual(words[-1], "out/launcher_pull.mp4")
        self.assertNotIn("copy", words)


class Films(unittest.TestCase):
    def test_each_part_is_written_and_named_by_its_hash(self):
        calls = []

        def ffmpeg(words, **_):
            calls.append(words)
            with open(words[-1], "wb") as file:
                file.write(os.path.basename(words[-1]).encode())
            return SimpleNamespace(returncode=0, stderr="")

        with tempfile.TemporaryDirectory() as folder:
            found = film.cuts(RUN, RUN_ZERO)
            hashes = film.cut_all("board.mp4", found, os.path.join(folder, "films"), ffmpeg)
            self.assertEqual(len(calls), 2)
            self.assertEqual(hashes["launcher_pull"], film.sha256_of(os.path.join(folder, "films", "launcher_pull.mp4")))
            kept = film.record(RUN, ("board.mp4", "ab" * 32), found, hashes)
        self.assertEqual((kept["format"], kept["version"], kept["commit"], kept["place"]),
                         (film.FORMAT, 1, "6f9b21d8", "esp32s3_amoled_175"))
        self.assertEqual([f["file"] for f in kept["films"]], ["launcher_choice.mp4", "launcher_pull.mp4"])
        self.assertEqual(kept["films"][1], {"name": "launcher_pull", "title": "A pull of the grid",
                                            "file": "launcher_pull.mp4", "sha256": hashes["launcher_pull"],
                                            "from": 19.0, "seconds": 15.5})
        self.assertEqual(kept["film"], {"file": "board.mp4", "sha256": "ab" * 32})  # a name, no path of the machine

    def test_a_part_that_was_not_written_is_said_and_not_recorded(self):
        complaints = []
        with tempfile.TemporaryDirectory() as folder:
            found = film.cuts(RUN, RUN_ZERO)
            failing = lambda words, **_: SimpleNamespace(returncode=1, stderr="no such film")  # noqa: E731
            hashes = film.cut_all("board.mp4", found, folder, failing, complaints.append)
        self.assertEqual(hashes, {})
        self.assertEqual(len(complaints), 2)
        self.assertIn("no such film", complaints[0])
        self.assertEqual(film.record(RUN, ("board.mp4", ""), found, hashes)["films"], [])

    def test_a_film_that_cannot_be_asked_has_no_length(self):
        def missing(*_, **__):
            raise OSError("no ffprobe")
        self.assertIsNone(film.length_of("board.mp4", missing))
        self.assertIsNone(film.length_of("board.mp4", lambda *_, **__: SimpleNamespace(stdout="N/A\n")))
        self.assertEqual(film.length_of("board.mp4", lambda *_, **__: SimpleNamespace(stdout="139.2\n")), 139.2)


class Asked(unittest.TestCase):
    def ask(self, folder, *words):
        said = io.StringIO()
        with contextlib.redirect_stderr(said), contextlib.redirect_stdout(io.StringIO()):
            status = film.main([*words, "--out", os.path.join(folder, "films")])
        return status, said.getvalue()

    def test_a_film_that_is_not_there_is_said_once_and_nothing_is_written(self):
        with tempfile.TemporaryDirectory() as folder:
            status, said = self.ask(folder, "--film", os.path.join(folder, "none.mp4"), "--film-ended", "10",
                                    "--run", os.path.join(folder, "run.json"))
            self.assertEqual(status, 2)
            self.assertEqual(said.count("\n"), 1)
            self.assertIn("there is no film", said)
            self.assertFalse(os.path.exists(os.path.join(folder, "films")))

    def test_a_film_with_no_moment_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            board, run = os.path.join(folder, "board.mp4"), os.path.join(folder, "run.json")
            with open(board, "wb") as file:
                file.write(b"no film at all")
            with open(run, "w", encoding="utf-8") as file:
                json.dump(RUN, file)
            status, said = self.ask(folder, "--film", board, "--run", run)
            self.assertEqual(status, 2)
            self.assertIn("--film-ended or --film-started", said)
            self.assertFalse(os.path.exists(os.path.join(folder, "films")))


if __name__ == "__main__":
    unittest.main()
