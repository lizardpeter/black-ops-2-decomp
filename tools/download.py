"""Downloads for the tools and tests, over https from R2. A connection that drops, times out or ends early, and a server
that is briefly overloaded, is tried again; a wrong address (404) or a refusal is not. One dropped connection among
thousands would otherwise end a check that has run for hours.
"""
import http.client
import time
import urllib.error
import urllib.request
from pathlib import Path

ATTEMPTS = 6
FIRST_WAIT = 1.0  # seconds, doubled each time
BUSY = (408, 425, 429, 500, 502, 503, 504)


def _again(attempt):
    """attempt()'s result, tried again when it fails in a way that passes."""
    for i in range(ATTEMPTS):
        try:
            return attempt()
        except urllib.error.HTTPError as e:
            if e.code not in BUSY or i == ATTEMPTS - 1:
                raise
        except (OSError, http.client.HTTPException):  # URLError, timeouts and dropped connections are OSErrors
            if i == ATTEMPTS - 1:
                raise
        time.sleep(FIRST_WAIT * 2 ** i)


def _open(url, headers=None):
    return urllib.request.urlopen(
        urllib.request.Request(url, headers={"User-Agent": "black-ops-2-decomp/fetch", **(headers or {})}), timeout=90)


def _complete(response, got):
    want = response.headers.get("Content-Length")
    if want is not None and got != int(want):
        raise http.client.IncompleteRead(b"", int(want) - got)


def get(url, offset=None, size=None):
    """The bytes at url, or size of them from offset."""
    def attempt():
        with _open(url, {"Range": f"bytes={offset}-{offset + size - 1}"} if offset is not None else None) as r:
            data = r.read()
            _complete(r, len(data))
            return data
    return _again(attempt)


def save(url, path):
    """url into the file path, which only ever holds the whole of it."""
    path = Path(path)
    partial = path.with_name(path.name + ".part")

    def attempt():
        got = 0
        with _open(url) as r, open(partial, "wb") as f:
            while chunk := r.read(1 << 20):
                f.write(chunk)
                got += len(chunk)
            _complete(r, got)
        partial.replace(path)
    _again(attempt)
    return path
