#!/usr/bin/env python3
"""Tests of tools/board_music.py against a board made of a few lines."""

import os
import sys
import unittest
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import board_music  # noqa: E402


class FakeBoard:
    """Asks for each part as songs_in.cpp does, with a line of the log between its answers."""

    def __init__(self, refuses=None):
        self.out, self.kept, self.song, self.refuses = b"", b"", None, refuses

    @property
    def in_waiting(self):
        return len(self.out)

    def read(self, count):
        read, self.out = self.out[:count], self.out[count:]
        return read

    def write(self, sent):
        if self.refuses:
            self.out += f"\nSONG-REFUSED {self.refuses}\n".encode()
            return
        if self.song is None:
            _, size, crc, self.name = sent.decode().split()
            self.song = int(size), int(crc, 16)
        else:
            self.kept += sent
        size, crc = self.song
        self.out += b"I (12) net: online\r\n"
        if len(self.kept) < size:
            self.out += f"\r\nSONG-SEND {len(self.kept)}\r\n".encode()
        else:
            assert zlib.crc32(self.kept) == crc
            self.out += f"\r\nSONG-KEPT {size}\r\n".encode()


class Send(unittest.TestCase):
    def test_a_song_arrives_whole_in_parts(self):
        board, data = FakeBoard(), bytes(range(256)) * 20 + b"end"
        board_music.send(board, "a-song.mp3", data)
        self.assertEqual((board.name, board.kept), ("a-song.mp3", data))

    def test_a_refusal_says_why(self):
        with self.assertRaisesRegex(board_music.NotSent, "on the card already"):
            board_music.send(FakeBoard("it is on the card already"), "a.mp3", b"x")

    def test_a_name_that_leaves_the_folder_is_not_sent(self):
        for name in ("../a.mp3", "a b.mp3", "a.wav", ".mp3", "a" * 64 + ".mp3"):
            with self.assertRaises(board_music.NotSent):
                board_music.announcement(name, b"x")


if __name__ == "__main__":
    unittest.main()
