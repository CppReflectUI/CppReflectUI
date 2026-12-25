#!/usr/bin/env python3
"""Tests of tools/board_soak.py, with no board: a console of its own and a clock of its own."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import board_screen  # noqa: E402
import board_soak  # noqa: E402

FREE = r"own RAM: (\d+) free"
ERRORS = r"^E \("
LIMIT = board_soak.DEFAULT_SILENT_S


class Heard(unittest.TestCase):
    def test_a_quiet_console_held(self):
        soaked = board_soak.Soak()
        soaked.hear(0.0, "I (12) app: started\nI (13) app: fine\n")
        self.assertEqual((soaked.lines, soaked.restarts(), soaked.counts["crash"]), (2, 0, 0))
        self.assertTrue(soaked.held(LIMIT))

    def test_a_restart_and_a_crash_are_counted_and_do_not_hold(self):
        soaked = board_soak.Soak()
        soaked.hear(0.0, "started\n")
        soaked.hear(60.0, "Guru Meditation Error: Core 0 panic'ed\nrst:0xc (RTC_SW_CPU_RST),boot:0x8\n")
        self.assertEqual((soaked.restarts(), soaked.counts["crash"]), (1, 1))
        self.assertFalse(soaked.held(LIMIT))

    def test_a_time_since_the_start_that_falls_is_a_restart(self):
        soaked = board_soak.Soak()
        soaked.hear(0.0, "I (900) app: started\n")
        soaked.hear(60.0, "I (61000) app: fine\n\x1b[0;32mI (2400) app: started\x1b[0m\nW (2500) app: again\n")
        self.assertEqual(soaked.restarts(), 1)
        self.assertFalse(soaked.held(LIMIT))

    def test_a_time_that_only_rises_is_no_restart(self):
        soaked = board_soak.Soak()
        soaked.hear(0.0, "I (900) app: started\nown RAM: 100 free\nE (901) app: x\nI (901) app: same\n")
        self.assertEqual(soaked.restarts(), 0)

    def test_the_fall_of_opening_the_port_is_none(self):
        soaked = board_soak.Soak()
        soaked.hear(0.0, "I (500000) app: long up\n")
        soaked.hear(1.0, "I (300) app: started\n")
        soaked.hear(60.0, "I (59000) app: fine\n")
        self.assertEqual(soaked.restarts(), 0)

    def test_each_kind_of_crash_line_is_one(self):
        for line in ("abort() was called at PC 0x4200", "***ERROR*** A stack overflow in task main", "Stack canary watchpoint triggered", "terminate called without an active exception"):
            soaked = board_soak.Soak()
            soaked.hear(0.0, line + "\n")
            self.assertEqual(soaked.counts["crash"], 1, line)

    def test_the_restart_of_opening_the_port_is_none(self):
        soaked = board_soak.Soak()
        soaked.hear(100.0, "")
        soaked.hear(100.0 + board_soak.OPENING_S, "rst:0x15 (USB_UART_CHIP_RESET)\n")
        self.assertTrue(soaked.held(LIMIT))
        soaked.hear(100.1 + board_soak.OPENING_S, "rst:0xc (RTC_SW_CPU_RST)\n")
        self.assertEqual(soaked.restarts(), 1)
        self.assertFalse(soaked.held(LIMIT))

    def test_a_crash_while_the_port_opens_is_a_crash(self):
        soaked = board_soak.Soak()
        soaked.hear(0.0, "abort() was called\n")
        self.assertEqual(soaked.counts["crash"], 1)

    def test_a_line_cut_between_two_reads_is_one_line(self):
        soaked = board_soak.Soak()
        soaked.hear(0.0, "Guru Medi")
        self.assertEqual((soaked.lines, soaked.counts["crash"]), (0, 0))
        soaked.hear(0.1, "tation Error\n")
        self.assertEqual((soaked.lines, soaked.counts["crash"]), (1, 1))

    def test_the_number_keeps_its_least_and_its_last(self):
        soaked = board_soak.Soak(FREE)
        soaked.hear(0.0, "own RAM: 9000 free\nown RAM: 4000 free\nown RAM: 7000 free\n")
        self.assertEqual((soaked.lowest, soaked.latest), (4000, 7000))
        self.assertIn("7000 now and 4000 at least", soaked.minute_line(1))

    def test_silence_is_the_longest_time_with_nothing_heard(self):
        soaked = board_soak.Soak()
        for at, text in ((0.0, "a\n"), (5.0, ""), (40.0, "b\n"), (50.0, ""), (60.0, "c\n")):
            soaked.hear(at, text)
        self.assertEqual(soaked.longest_silence, 40.0)
        self.assertTrue(soaked.held(40.0))
        self.assertFalse(soaked.held(39.0))

    def test_a_console_that_never_speaks_is_silent_from_the_first_read(self):
        soaked = board_soak.Soak()
        soaked.hear(10.0, "")
        soaked.hear(25.0, "")
        self.assertEqual(soaked.longest_silence, 15.0)


class Table(unittest.TestCase):
    def test_it_says_what_was_counted_and_no_line_of_the_console(self):
        soaked = board_soak.Soak(FREE)
        soaked.hear(0.0, "the network is HOME-SECRET\nown RAM: 5120 free\n")
        table = soaked.table(30, 4, LIMIT)
        self.assertNotIn("HOME-SECRET", table + soaked.minute_line(1))
        for row in ("| Time | 30 min |", "| Console lines | 2 |", "| Steps sent | 4 |", "| Crashes | 0 |", "| The number watched | 5120 now and 5120 at least |", "| Held | yes |"):
            self.assertIn(row, table)

    def test_a_number_never_said_and_a_board_that_fell(self):
        soaked = board_soak.Soak(FREE)
        soaked.hear(0.0, "")
        soaked.hear(30.0, "rst:0x3 (SW_RESET)\n")
        table = soaked.table(1, 0, LIMIT)
        self.assertIn("| The number watched | never said |", table)
        self.assertIn("| Restarts nobody asked for | 1 |", table)
        self.assertIn("| Held | NO |", table)

    def test_a_refused_line_is_counted_and_does_not_hold(self):
        soaked = board_soak.Soak(refuse=ERRORS)
        soaked.hear(0.0, "I (12) app: started\nE (40) sdmmc_cmd: not enough mem\nW (41) map: a tile\nE (42) diskio: failed\n")
        self.assertEqual(soaked.refused, 2)
        self.assertFalse(soaked.held(LIMIT))
        self.assertIn("| Lines refused | 2 |", soaked.table(1, 0, LIMIT))

    def test_no_refused_line_holds_and_says_none(self):
        soaked = board_soak.Soak(refuse=ERRORS)
        soaked.hear(0.0, "I (12) app: started\n")
        self.assertTrue(soaked.held(LIMIT))
        self.assertIn("| Lines refused | 0 |", soaked.table(1, 0, LIMIT))

    def test_without_a_pattern_no_line_is_refused(self):
        soaked = board_soak.Soak()
        soaked.hear(0.0, "E (40) sdmmc_cmd: not enough mem\n")
        self.assertTrue(soaked.held(LIMIT))
        self.assertNotIn("refused", soaked.table(1, 0, LIMIT))

    def test_without_a_number_there_is_no_row_for_one(self):
        self.assertNotIn("number", board_soak.Soak().table(1, 0, LIMIT))


class Link:
    """A console that says one line at each read and keeps what was written to it."""

    def __init__(self):
        self.written, self.rts, self.pulses = [], False, []

    def read(self, _most):
        return b"tick\n"

    def write(self, line):
        self.written.append(line)

    def __setattr__(self, name, value):
        if name == "rts" and "pulses" in self.__dict__:
            self.pulses.append(value)
        object.__setattr__(self, name, value)


class Clock:
    """A clock that moves by a step each time it is read."""

    def __init__(self, step):
        self.at, self.step = 0.0, step

    def __call__(self):
        self.at += self.step
        return self.at


class Run(unittest.TestCase):
    def test_steps_go_out_in_a_ring_at_their_pace(self):
        link, said = Link(), []
        lines = [board_soak.line_of("swipe:1,2,3,4,5"), board_soak.line_of("pinch:1,2,3,4,5,6,7,8,9")]
        sent = board_soak.soak(link, lines, board_soak.Soak(), seconds=100, every=30, now=Clock(1.0), say=said.append)
        self.assertEqual(sent, 3)
        self.assertEqual(link.written, [b"w 1 2 3 4 5\n", b"p 1 2 3 4 5 6 7 8 9\n", b"w 1 2 3 4 5\n"])
        self.assertEqual(len(said), 1)
        self.assertTrue(said[0].startswith("minute 1: "))

    def test_no_steps_means_it_only_listens(self):
        link, soaked = Link(), board_soak.Soak()
        self.assertEqual(board_soak.soak(link, [], soaked, seconds=10, every=1, now=Clock(1.0), say=lambda _: None), 0)
        self.assertEqual(link.written, [])
        self.assertGreater(soaked.lines, 0)

    def test_a_picture_is_no_step_of_a_soak(self):
        with self.assertRaises(board_screen.BadScreen):
            board_soak.line_of("screen:face.png")

    def test_a_restart_is_one_pulse(self):
        link, waited = Link(), []
        board_soak.restart(link, wait=waited.append)
        self.assertEqual((link.pulses, waited), ([True, False], [board_soak.RESTART_PULSE_S]))

    def test_the_arguments_have_their_defaults(self):
        args = board_soak.arguments(["/dev/port", "swipe:1,2,3,4,5", "--least", FREE])
        self.assertEqual((args.minutes, args.every, args.silent, args.restart), (board_soak.DEFAULT_MINUTES, board_soak.DEFAULT_EVERY_S, LIMIT, False))
        self.assertEqual((args.steps, args.least, args.refuse), (["swipe:1,2,3,4,5"], FREE, None))
        self.assertEqual(board_soak.arguments(["/dev/port", "--refuse", ERRORS]).refuse, ERRORS)


if __name__ == "__main__":
    unittest.main()
