"""Exercise the same authenticated radio requests the page sends to the mock."""
import importlib.util
import json
from pathlib import Path
import sys
import threading
import unittest
from urllib.error import HTTPError
from urllib.parse import urlencode
from urllib.request import Request, urlopen

TOOLS = Path(__file__).resolve().parents[1] / "tools"


class WebRadioTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        spec = importlib.util.spec_from_file_location("companion", TOOLS / "companion-panel-mock.py")
        mock = importlib.util.module_from_spec(spec)
        sys.path.insert(0, str(TOOLS))
        try:
            spec.loader.exec_module(mock)
        finally:
            sys.path.pop(0)
        mock.dev["app_connected"] = False
        server = mock.ThreadingHTTPServer(("127.0.0.1", 0), mock.Handler)
        cls.addClassCleanup(server.server_close)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        cls.addClassCleanup(server.shutdown)
        cls.base = f"http://127.0.0.1:{server.server_port}"
        with urlopen(cls.base + "/login", b"", timeout=5) as response:
            cls.token = response.read().decode()

    def api(self, op, data=None):
        query = urlencode({"op": op, **(data or {})})
        req = Request(self.base + "/api/farscape?" + query, None if data is None else b"",
                      {"X-Auth-Token": self.token})
        with urlopen(req, timeout=5) as response:
            return json.load(response)

    profile = dict(freq=916575, bw=62500, sf=7, cr=7, tx=10, hash=2, repeat=0)

    def test_regional_preset_and_idempotent_save(self):
        self.assertIn(["Australia (Narrow)", 916.575, 62.5, 7, 7, 2], self.api("presets"))
        before = self.api("state")
        for _ in range(2):
            self.assertTrue(self.api("radio", self.profile)["ok"])
        after = self.api("state")
        self.assertEqual(after["cfg"], before["cfg"] + 1)
        self.assertEqual(after["radio"]["freq"], 916.575)
        self.assertEqual(after["radio"]["bw"], 62.5)
        self.assertEqual(after["radio"]["hash"], 2)

    def test_invalid_profile_is_not_partially_saved(self):
        before = self.api("state")
        for field, invalid in [("freq", 960001), ("bw", 62501), ("sf", 13), ("cr", "7x"),
                               ("tx", 23), ("hash", 0), ("repeat", 1), ("tx", "")]:
            with self.subTest(field=field), self.assertRaises(HTTPError) as err:
                self.api("radio", {**self.profile, field: invalid})
            self.assertEqual(err.exception.code, 400)
        after = self.api("state")
        self.assertEqual(after["radio"], before["radio"])
        self.assertEqual(after["cfg"], before["cfg"])

    def test_ota_upload(self):
        import hashlib

        state = self.api("state")
        image = b"\xe9" + bytes(4096)
        digest = hashlib.sha256(image).hexdigest()

        def upload(build, sha):
            headers = {"X-Auth-Token": self.token}
            if build:
                headers["X-Firmware-Build"] = build
            if sha:
                headers["X-Firmware-SHA256"] = sha
            request = Request(self.base + "/api/firmware-update", image, headers)
            with urlopen(request, timeout=5) as response:
                return response.read()

        self.assertEqual(upload(state["build"], digest), b"OK")
        self.assertEqual(upload(None, None), b"OK")
        for build, sha in (("wrong", digest), (None, digest), (state["build"], "0" * 64), (state["build"], None)):
            with self.assertRaises(HTTPError) as error:
                upload(build, sha)
            self.assertEqual(error.exception.code, 400)
