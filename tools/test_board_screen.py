#!/usr/bin/env python3
"""Tests of tools/board_screen.py: the decoder of a board's screen, with no board."""

import os
import struct
import sys
import unittest
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import board_screen  # noqa: E402

RED, WHITE = 0xF800, 0xFFFF


class Decode(unittest.TestCase):
    def test_runs_become_pixels_in_order(self):
        text = "I (12) boot: noise\nSCREEN-BEGIN 2 2\n0003F8000001FFFF\nSCREEN-END 2\n"
        width, height, rgb = board_screen.decode(text)
        self.assertEqual((width, height), (2, 2))
        self.assertEqual(rgb, bytes((255, 0, 0)) * 3 + bytes((255, 255, 255)))

    def test_each_channel_reaches_its_ends(self):
        self.assertEqual(board_screen.rgb_of(0x0000), bytes((0, 0, 0)))
        self.assertEqual(board_screen.rgb_of(WHITE), bytes((255, 255, 255)))
        self.assertEqual(board_screen.rgb_of(0x07E0), bytes((0, 255, 0)))
        self.assertEqual(board_screen.rgb_of(0x001F), bytes((0, 0, 255)))

    def test_a_cut_picture_is_refused(self):
        with self.assertRaisesRegex(board_screen.BadScreen, "cut"):
            board_screen.decode("SCREEN-BEGIN 2 2\n0003F800\n")

    def test_a_lost_run_is_refused(self):
        with self.assertRaisesRegex(board_screen.BadScreen, "2 runs, 1 arrived"):
            board_screen.decode("SCREEN-BEGIN 2 2\n0004F800\nSCREEN-END 2\n")

    def test_too_few_pixels_are_refused(self):
        with self.assertRaisesRegex(board_screen.BadScreen, "3 pixels arrived"):
            board_screen.decode("SCREEN-BEGIN 2 2\n0003F800\nSCREEN-END 1\n")

    def test_a_broken_line_is_refused(self):
        with self.assertRaisesRegex(board_screen.BadScreen, "whole number"):
            board_screen.decode("SCREEN-BEGIN 2 2\n0004F80\nSCREEN-END 1\n")
        with self.assertRaisesRegex(board_screen.BadScreen, "not hex"):
            board_screen.decode("SCREEN-BEGIN 2 2\n0004F8zz\nSCREEN-END 1\n")

    def test_no_screen_is_refused(self):
        with self.assertRaisesRegex(board_screen.BadScreen, "no SCREEN-BEGIN"):
            board_screen.decode("I (12) boot: nothing\n")


class Steps(unittest.TestCase):
    def test_a_swipe_is_one_line_of_five_numbers(self):
        self.assertEqual(board_screen.swipe_line("400,233,60,233,150"), b"w 400 233 60 233 150\n")

    def test_a_pinch_is_one_line_of_nine_numbers(self):
        self.assertEqual(
            board_screen.pinch_line("150,233,60,233,316,233,406,233,600"), b"p 150 233 60 233 316 233 406 233 600\n"
        )

    def test_a_pinch_with_no_time_or_a_missing_number_is_refused(self):
        with self.assertRaises(board_screen.BadScreen):
            board_screen.pinch_line("150,233,60,233,316,233,406,233,0")
        with self.assertRaises(board_screen.BadScreen):
            board_screen.pinch_line("150,233,60,233,316,233,406,233")

    def test_a_swipe_with_no_time_is_refused(self):
        with self.assertRaisesRegex(board_screen.BadScreen, "x0,y0,x1,y1,ms"):
            board_screen.swipe_line("400,233,60,233")
        with self.assertRaisesRegex(board_screen.BadScreen, "x0,y0,x1,y1,ms"):
            board_screen.swipe_line("400,233,60,233,0")

    def test_an_unknown_step_is_refused(self):
        with self.assertRaisesRegex(board_screen.BadScreen, "a step is"):
            board_screen.run(None, "tap:1,2")


class Png(unittest.TestCase):
    def test_the_file_holds_the_pixels(self):
        png = board_screen.png_of(2, 1, bytes((255, 0, 0, 0, 0, 255)))
        self.assertEqual(png[:8], b"\x89PNG\r\n\x1a\n")
        self.assertEqual(struct.unpack(">II", png[16:24]), (2, 1))
        data_at = png.index(b"IDAT") + 4
        length = struct.unpack(">I", png[data_at - 8 : data_at - 4])[0]
        self.assertEqual(zlib.decompress(png[data_at : data_at + length]), b"\x00" + bytes((255, 0, 0, 0, 0, 255)))


if __name__ == "__main__":
    unittest.main()
