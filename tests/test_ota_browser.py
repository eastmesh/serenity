"""Optional integration tests with Playwright, system Chromium and the local mock."""
import hashlib
import importlib.util
from pathlib import Path
import shutil
import sys
import threading
import unittest

try:
    from playwright.sync_api import sync_playwright
except ImportError:
    sync_playwright = None


@unittest.skipUnless(sync_playwright and shutil.which("chromium"), "requires Playwright and Chromium")
class BrowserUpdateTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tools = Path(__file__).resolve().parents[1] / "tools"
        spec = importlib.util.spec_from_file_location("companion", tools / "companion-panel-mock.py")
        mock = importlib.util.module_from_spec(spec)
        sys.path.insert(0, str(tools))
        try:
            spec.loader.exec_module(mock)
        finally:
            sys.path.pop(0)
        server = mock.ThreadingHTTPServer(("127.0.0.1", 0), mock.Handler)
        cls.addClassCleanup(server.server_close)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        cls.addClassCleanup(server.shutdown)
        cls.base = f"http://127.0.0.1:{server.server_port}"
        cls.build = mock.BUILD
        pw = sync_playwright().start()
        cls.addClassCleanup(pw.stop)
        cls.browser = pw.chromium.launch(executable_path=shutil.which("chromium"))
        cls.addClassCleanup(cls.browser.close)

    def test_update_on_plain_http(self):
        for touch in (False, True):
            with self.subTest(touch=touch):
                self.check_update(touch)

    def check_update(self, touch):
        page = self.browser.new_page(has_touch=touch, viewport={"width": 375 if touch else 1280, "height": 800})
        self.addCleanup(page.close)
        page.set_default_timeout(20000)
        page.on("dialog", lambda dialog: dialog.accept())
        click = page.tap if touch else page.click
        image = b"\xe9" + bytes(120000)
        digest = hashlib.sha256(image).hexdigest()
        name = f"serenity-{self.build}.bin"
        asset = dict(name=name, digest="sha256:" + digest, size=len(image))
        release = dict(tag_name="v999.0.0-1.19.0", assets=[asset])
        payload = image[:-1] + b"!"
        requests, uploads = [], []

        def route(request_route):
            request = request_route.request
            # A real LAN device has no secure context. Loopback would mask that.
            if request.url.startswith("http://node.test/"):
                if request.url.endswith("/api/firmware-update"):
                    uploads.append(request.headers)
                response = request_route.fetch(url=request.url.replace("http://node.test", self.base))
                return request_route.fulfill(response=response)
            requests.append(request.headers)
            cors = {"access-control-allow-origin": "*"}
            if request.url == "https://api.github.com/repos/eastmesh/serenity/releases/latest":
                return request_route.fulfill(json=release, headers=cors)
            if request.url == f"https://raw.githubusercontent.com/eastmesh/serenity/ota/{name}?sha256={digest}":
                return request_route.fulfill(body=payload, headers=cors)
            return request_route.abort()

        page.route("**/*", route)
        page.goto("http://node.test/")
        click("#tabSettings")
        self.assertFalse(page.evaluate("isSecureContext"))
        click("#fwInstall")
        page.get_by_text("Download or verification failed.", exact=False).wait_for()
        self.assertFalse(uploads)
        for bad, message in [(dict(asset, name=name.replace(".bin", "-merged.bin")), "No verified"),
                             (dict(asset, size=9000000), "exceeds")]:
            release["assets"] = [bad]
            click("#fwCheck")
            page.get_by_text(message, exact=False).wait_for()
            self.assertFalse(page.is_visible("#fwInstall"))
        release["assets"] = [asset]
        payload = image
        click("#fwCheck")
        click("#fwInstall")
        page.get_by_text("Installed. Waiting", exact=False).wait_for()
        self.assertEqual(len(uploads), 1)
        self.assertEqual(uploads[0]["x-firmware-sha256"], digest)
        self.assertEqual(uploads[0]["x-firmware-build"], self.build)
        self.assertTrue(all("x-auth-token" not in h and "referer" not in h for h in requests))
        page.close()
