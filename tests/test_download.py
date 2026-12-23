#!/usr/bin/env python3
"""tools/download.py against a server that drops connections, cuts answers short and is busy, then answers."""
import http.server
import sys
import tempfile
import threading
import urllib.error
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import download  # noqa: E402

DATA = bytes(range(256)) * 5000
script, asked = [], []


class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        asked.append(self.path)
        step = script.pop(0) if script else "ok"
        if step == "drop":
            self.close_connection = True
            return
        if isinstance(step, int):
            return self.send_error(step)
        data, code = DATA, 200
        if "Range" in self.headers:
            a, b = map(int, self.headers["Range"].split("=")[1].split("-"))
            data, code = DATA[a:b + 1], 206
        self.send_response(code)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data[:len(data) // 2] if step == "cut" else data)

    def log_message(self, *args):
        pass


def main():
    download.FIRST_WAIT = 0.01
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = f"http://127.0.0.1:{server.server_port}/x"

    def expect(steps, tries, call):
        script[:], asked[:] = steps, []
        result = call()
        assert len(asked) == tries, (steps, len(asked))
        return result

    def refused(code):
        try:
            download.get(url)
        except urllib.error.HTTPError as e:
            return e.code == code
        return False
    assert expect(["drop", 503, "cut"], 4, lambda: download.get(url)) == DATA
    assert expect(["cut", "drop"], 3, lambda: download.get(url, 1000, 77)) == DATA[1000:1077]
    assert expect([404], 1, lambda: refused(404)) and expect([403], 1, lambda: refused(403))
    assert expect([500] * 9, download.ATTEMPTS, lambda: refused(500))
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "f"
        expect(["cut", "ok"], 2, lambda: download.save(url, path))
        assert path.read_bytes() == DATA and list(Path(tmp).iterdir()) == [path]
        try:
            expect([404], 1, lambda: download.save(url, Path(tmp) / "g"))
            raise SystemExit("a missing file was saved")
        except urllib.error.HTTPError:
            assert not (Path(tmp) / "g").exists()
    print("downloads: dropped, cut and busy answers are tried again, refusals are not")


if __name__ == "__main__":
    main()
