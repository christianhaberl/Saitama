#!/usr/bin/env python3
# Saitama — tests for download_tiles.check_tile_response (no network)
# Copyright 2026 Saitama — GPL-3.0-or-later
#
# Run: python3 scripts/test_download_tiles.py

import hashlib
import importlib.util
import os
import unittest

_here = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("download_tiles", os.path.join(_here, "download_tiles.py"))
dt = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(dt)

PNG = b"\x89PNG\r\n\x1a\n" + b"\x00" * 64
JPEG = b"\xff\xd8\xff\xe0" + b"\x00" * 64
WEBP = b"RIFF\x10\x00\x00\x00WEBPVP8 " + b"\x00" * 32
HTML = b"<html><body>Access blocked</body></html>"


class CheckTileResponse(unittest.TestCase):
    def check(self, status, ctype, body):
        headers = {"Content-Type": ctype} if ctype is not None else {}
        return dt.check_tile_response(status, headers, body)

    def test_real_tiles_are_saved(self):
        self.assertEqual(self.check(200, "image/png", PNG), (True, None))
        self.assertEqual(self.check(200, "image/jpeg", JPEG), (True, None))
        self.assertEqual(self.check(200, "image/webp", WEBP), (True, None))
        self.assertEqual(self.check(200, None, PNG), (True, None))      # no header: trust the bytes

    def test_refusing_statuses_stop(self):
        for status in (401, 403, 418, 429, 451):
            save, stop = self.check(status, "image/png", PNG)          # block image with 403
            self.assertFalse(save)
            self.assertIn(str(status), stop)

    def test_other_errors_skip_the_tile(self):
        self.assertEqual(self.check(404, "text/html", HTML), (False, None))
        self.assertEqual(self.check(500, None, b""), (False, None))

    def test_error_page_with_200_stops(self):
        save, stop = self.check(200, "text/html; charset=utf-8", HTML)
        self.assertFalse(save)
        self.assertIn("text/html", stop)

    def test_non_image_body_stops(self):
        save, stop = self.check(200, "image/png", HTML)
        self.assertFalse(save)
        self.assertIsNotNone(stop)
        save, stop = self.check(200, "image/webp", b"RIFF\x10\x00\x00\x00WAVEfmt ")
        self.assertFalse(save)
        self.assertIsNotNone(stop)

    def test_known_block_image_stops(self):
        body = PNG + b"blocked"
        dt.BLOCKED_TILE_MD5.add(hashlib.md5(body).hexdigest())
        try:
            save, stop = self.check(200, "image/png", body)
            self.assertFalse(save)
            self.assertIn("Access blocked", stop)
        finally:
            dt.BLOCKED_TILE_MD5.discard(hashlib.md5(body).hexdigest())

    def test_listed_hashes(self):
        self.assertIn("8e8d1ff492c2bdae445a83ccdb8e449f", dt.BLOCKED_TILE_MD5)
        self.assertIn("c069a15b2cc2d6b6f527ad09eb93c61a", dt.BLOCKED_TILE_MD5)


class FakeResponse:
    def __init__(self, status, ctype, body):
        self.status_code, self.content = status, body
        self.headers = {"Content-Type": ctype}


class FakeSession:
    def __init__(self, responses):
        self.headers, self.responses, self.calls = {}, list(responses), 0

    def get(self, url, timeout=None):
        self.calls += 1
        return self.responses.pop(0) if self.responses else FakeResponse(200, "image/png", PNG)


class DownloadLoop(unittest.TestCase):
    def run_with(self, responses, tmp):
        session = FakeSession(responses)
        dt.requests.Session = lambda: session
        dt.RATE_LIMIT_DELAY = 0
        import contextlib, io
        try:
            with contextlib.redirect_stdout(io.StringIO()):   # its progress output
                dt.download_tiles(tmp, (13, 13), center=(0.0, 0.0), radius_km=10)
            exit_msg = None
        except SystemExit as e:
            exit_msg = str(e)
        return session, exit_msg

    def test_stops_at_first_refusal_and_saves_nothing(self):
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            session, msg = self.run_with([FakeResponse(403, "image/png", PNG)], tmp)
            self.assertEqual(session.calls, 1)
            self.assertIn("HTTP 403", msg)
            self.assertEqual(os.listdir(tmp), [])

    def test_gives_up_after_repeated_failures(self):
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            fails = [FakeResponse(503, "text/plain", b"busy")] * 20
            session, msg = self.run_with(fails, tmp)
            self.assertEqual(session.calls, dt.MAX_CONSECUTIVE_ERRORS)
            self.assertIn("in a row", msg)


if __name__ == "__main__":
    unittest.main()
