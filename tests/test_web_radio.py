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
        cls.mock = mock
        mock.dev["app_connected"] = False
        server = mock.ThreadingHTTPServer(("127.0.0.1", 0), mock.Handler)
        cls.addClassCleanup(server.server_close)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        cls.addClassCleanup(server.shutdown)
        cls.base = f"http://127.0.0.1:{server.server_port}"
        with urlopen(cls.base + "/login", b"", timeout=5) as response:
            cls.token = response.read().decode()

    def api(self, op, data=None, body=b""):
        query = urlencode({"op": op, **(data or {})})
        req = Request(self.base + "/api/farscape?" + query, None if data is None else body,
                      {"X-Auth-Token": self.token})
        with urlopen(req, timeout=5) as response:
            return json.load(response)

    def test_room_login(self):
        room = next(c["key"] for c in self.mock.CONTACTS if c["type"] == 3)
        query = {"key": room}
        for key, body, status in [(room, "é".encode() * 8, 400), (room, b"a\0b", 400),
                                  ("bad", b"", 400), (self.mock.CONTACTS[0]["key"], b"", 404)]:
            with self.assertRaises(HTTPError) as err:
                self.api("room-login", {"key": key}, body)
            self.assertEqual(err.exception.code, status)
        for password, result in [(b"wrong", "rejected"), (b"", "accepted"), (b"cafe", "accepted")]:
            sent = self.api("room-login", query, password)
            self.assertEqual(sent["state"], "waiting")
            with self.assertRaises(HTTPError) as err:
                self.api("room-login", query)
            self.assertEqual(err.exception.code, 409)
            self.mock.dev["room_login"] = (room, sent["id"], 0, self.mock.dev["room_login"][3])
            reply = self.api("room-login", query, None)
            self.assertEqual(reply, {"id": sent["id"], "state": result})

    def test_display_validation(self):
        values = dict(timeout=120, font=2, privacy=1, start=22, end=7, dashboard=1, step=10, partial=8)
        self.api("display", values)
        for k, v in (("step", 0), ("font", 3), ("end", 24), ("partial", 256)):
            with self.assertRaises(HTTPError):
                self.api("display", {**values, k: v})
        self.assertEqual(self.api("state")["display"], list(values.values()))

    def test_auto_reply_validation(self):
        with self.assertRaises(HTTPError):
            self.api("schedule", dict(to="c0", delay=60), b"obsolete")
        self.assertNotIn("jobs", self.api("state"))
        for mode, to, body in [("once", "all", b"test"), ("always", "c0", b"test"),
                               ("always", "all", b""), ("always", "all", "é".encode() * 77)]:
            with self.assertRaises(HTTPError):
                self.api("away", dict(to=to, mode=mode), body)

    def test_only_always_on_survives_restart(self):
        key = next(c["key"] for c in self.mock.CONTACTS if c["type"] == 1)
        for mode in ("once", "always"):
            self.api("away", dict(mode=mode, to="d" + key), b"Out")
            try:
                req = Request(self.base + "/api/command", b"reboot", {"X-Auth-Token": self.token})
                with urlopen(req, timeout=5) as response:
                    self.assertEqual(response.read(), b"OK")
                self.assertEqual(bool(self.api("state")["away"]), mode == "always")
            finally:
                self.api("away", dict(mode="off"))

    def test_auto_reply_modes(self):
        a, b = [c["key"] for c in self.mock.CONTACTS if c["type"] == 1][:2]
        room = next(c["key"] for c in self.mock.CONTACTS if c["type"] == 3)
        for mode, to, expected in [("once", "d" + a, [a]), ("always", "d" + a, [a, a]),
                                   ("always", "all", [b, a, a])]:
            self.api("away", dict(to=to, mode=mode), b"Out for now")
            try:
                with self.assertRaises(HTTPError):
                    self.api("away", dict(to=to, mode=mode), b"Other")
                with self.mock.lock:
                    start = self.mock.dev["seq"]
                    self.mock.add(peer=a, text="[Auto] Another auto reply")
                    self.mock.add(ch=0, text="channel")
                    for key in [room, b, a, a]:
                        self.mock.add(peer=key, text="Hello")
                    replies = [m for m in self.mock.dev["history"] if m["out"] and m["seq"] > start]
                self.assertEqual([(m["peer"], m["text"]) for m in replies],
                                 [(key, "[Auto] Out for now") for key in expected])
                self.assertEqual(bool(self.api("state")["away"]), mode == "always")
            finally:
                self.api("away", dict(mode="off"))
            self.assertIsNone(self.api("state")["away"])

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
