#!/usr/bin/env python3
"""The links tools/board_calendar.py sends, and those it refuses before they reach the board."""

import unittest

from board_calendar import LONGEST_LINK, problem_with


class Links(unittest.TestCase):
    def test_a_link_that_is_fetched_over_tls_is_sent(self):
        self.assertIsNone(problem_with("https://example.org/private-0f/basic.ics"))
        self.assertIsNone(problem_with("webcal://example.org/published/2/abc"))

    def test_a_secret_is_not_sent_in_the_clear(self):
        self.assertIn("https://", problem_with("http://example.org/basic.ics"))

    def test_a_link_the_board_would_cut_is_refused(self):
        whole = "https://" + "a" * (LONGEST_LINK - len("https://"))
        self.assertIsNone(problem_with(whole))
        self.assertIn(str(LONGEST_LINK), problem_with(whole + "a"))

    def test_what_is_no_link_is_refused(self):
        for wrong in ("", "example.org", "https://example.org/a b", "https://example.org/\u017c"):
            self.assertIsNotNone(problem_with(wrong), wrong)


if __name__ == "__main__":
    unittest.main()
