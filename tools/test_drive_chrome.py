#!/usr/bin/env python3
"""Tests of the wait for Chrome's page (tools/wasm/chrome-page.mjs), with no browser: a server
here stands for the DevTools port, and a shell script for a Chrome that dies."""

import json
import socket
import subprocess
import tempfile
import threading
import time
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

WASM = Path(__file__).resolve().parent / "wasm"
PAGE = {"type": "page", "webSocketDebuggerUrl": "ws://page"}
WORKER = {"type": "service_worker"}
# A wait that must end with a page, and one that must give up: both far above one question.
LONG_MS = 20_000
SHORT_MS = 1_000
POLL_MS = 20
LATE_SECONDS = 0.3
SCRIPT = """
import { waitForPage } from %s;
const [port, startMs, pollMs] = process.argv.slice(1).map(Number);
const { target } = await waitForPage({ port, startMs, pollMs, exited: () => null });
console.log(target.webSocketDebuggerUrl);
"""


def free_port():
    """A port that nobody listens on, so a connection to it is refused."""
    with socket.socket() as taken:
        taken.bind(("127.0.0.1", 0))
        return taken.getsockname()[1]


def server(answers, port):
    """A DevTools port that gives the answers in turn and repeats the last one. An answer of None
    holds the question until the caller gives up."""

    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            answer = answers.pop(0) if len(answers) > 1 else answers[0]
            if answer is None:
                time.sleep(SHORT_MS * 2 / 1000)
                return
            body = json.dumps(answer).encode()
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *args):
            pass

    made = HTTPServer(("127.0.0.1", port), Handler)
    threading.Thread(target=made.serve_forever, daemon=True).start()
    return made


def wait(port, start_ms):
    script = SCRIPT % json.dumps((WASM / "chrome-page.mjs").as_uri())
    return subprocess.run(["node", "--input-type=module", "-e", script, str(port), str(start_ms), str(POLL_MS)],
                          capture_output=True, text=True, timeout=60)


class WaitForPage(unittest.TestCase):
    def serving(self, answers, port=0):
        made = server(answers, port)
        self.addCleanup(made.server_close)
        self.addCleanup(made.shutdown)
        return made.server_address[1]

    def test_a_port_that_opens_late_gives_its_page(self):
        port = free_port()
        timer = threading.Timer(LATE_SECONDS, self.serving, [[[PAGE]], port])
        timer.start()
        self.addCleanup(timer.join)
        run = wait(port, LONG_MS)
        self.assertEqual((run.returncode, run.stdout.strip()), (0, "ws://page"), run.stderr)

    def test_a_page_listed_late_is_waited_for(self):
        run = wait(self.serving([[], [WORKER], [WORKER, PAGE]]), LONG_MS)
        self.assertEqual((run.returncode, run.stdout.strip()), (0, "ws://page"), run.stderr)

    def test_no_page_fails_and_names_what_was_listed(self):
        run = wait(self.serving([[WORKER]]), SHORT_MS)
        self.assertNotEqual(run.returncode, 0)
        self.assertIn("listed no page, only: [service_worker]; Chrome was still running", run.stderr)

    def test_a_question_cut_by_the_limit_keeps_what_was_seen(self):
        run = wait(self.serving([[WORKER], None]), SHORT_MS)
        self.assertNotEqual(run.returncode, 0)
        self.assertIn("listed no page, only: [service_worker]", run.stderr)

    def test_a_port_that_never_opens_fails_and_says_so(self):
        run = wait(free_port(), SHORT_MS)
        self.assertNotEqual(run.returncode, 0)
        self.assertIn("the port did not answer (ECONNREFUSED)", run.stderr)

    def test_a_chrome_that_exits_ends_the_driver_at_once(self):
        with tempfile.TemporaryDirectory() as temp:
            chrome = Path(temp) / "chrome"
            chrome.write_text("#!/bin/sh\nexit 3\n")
            chrome.chmod(0o755)
            run = subprocess.run(["node", str(WASM / "drive-chrome.mjs"), "page.html", str(Path(temp) / "out"), str(chrome)],
                                 capture_output=True, text=True, timeout=30)
        self.assertNotEqual(run.returncode, 0)
        self.assertIn("Chrome exited with code 3", run.stderr)


if __name__ == "__main__":
    unittest.main()
