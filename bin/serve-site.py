#!/usr/bin/env python3
"""Serve only the built browser assets on the existing loopback listener.

A release's site never changes once published, so each file is read once and
kept: its ETag (content hash) lets a returning browser revalidate with
a 304 instead of downloading again (the 3.4 MB kit.json especially), and text
files go out gzipped to clients that accept it. Vite's /assets/ names carry
their content hash, so those are cached for a year without asking.
"""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import gzip
import hashlib
import mimetypes
from pathlib import Path
import sys
import threading
from urllib.parse import unquote, urlsplit

site = Path(sys.argv[1]).resolve()
COMPRESS = {'.json', '.js', '.mjs', '.css', '.html', '.svg', '.txt', '.wasm'}
cache, lock = {}, threading.Lock()


def entry(target):
    """(etag, body, gzipped body or None, content type) for a file in the site."""
    with lock:
        if target in cache:
            return cache[target]
    body = target.read_bytes()
    # A weak validator describes the same content across gzip/identity encodings.
    etag = 'W/"' + hashlib.sha256(body).hexdigest()[:32] + '"'
    packed = gzip.compress(body, 6, mtime=0) if target.suffix in COMPRESS and len(body) > 1024 else None
    kind = 'text/javascript' if target.suffix in ('.js', '.mjs') else mimetypes.guess_type(target.name)[0] or 'application/octet-stream'
    value = (etag, body, packed if packed and len(packed) < len(body) else None, kind)
    with lock:
        cache[target] = value
    return value


class Handler(SimpleHTTPRequestHandler):
    # HTTP/1.1: Chrome only revalidates (If-None-Match -> 304) what it got over 1.1 or later.
    protocol_version = 'HTTP/1.1'

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(site), **kwargs)

    def do_GET(self):
        self.serve(True)

    def do_HEAD(self):
        self.serve(False)

    def serve(self, with_body):
        path = unquote(urlsplit(self.path).path)
        if path == '/screen':                      # xyscreen web app lives at /screen/
            self.send_response(301)
            self.send_header('Location', '/screen/')
            self.send_header('Content-Length', '0')
            self.end_headers()
            return
        allowed = path in ('/', '/index.html', '/kit.json') or path.startswith('/assets/') or path.startswith('/screen/')
        target = (site / path.lstrip('/')).resolve()
        if allowed and target.is_dir():
            target = (target / 'index.html').resolve()
        if not allowed or not target.is_relative_to(site) or not target.is_file():
            self.send_error(404)
            return
        etag, body, packed, kind = entry(target)
        immutable = path.startswith('/assets/')
        validators = [tag.strip().removeprefix('W/') for tag in self.headers.get('If-None-Match', '').split(',')]
        if '*' in validators or etag.removeprefix('W/') in validators:
            self.send_response(304)
            self.send_header('ETag', etag)
            if packed is not None:
                self.send_header('Vary', 'Accept-Encoding')
            self.caching(immutable)
            self.end_headers()
            return
        accepts_gzip = False
        for item in self.headers.get('Accept-Encoding', '').lower().split(','):
            encoding, *params = item.strip().split(';')
            if encoding == 'gzip':
                try:
                    quality = next((float(p.strip()[2:]) for p in params if p.strip().startswith('q=')), 1)
                    accepts_gzip = quality > 0
                except ValueError:
                    pass
        gzipped = packed is not None and accepts_gzip
        data = packed if gzipped else body
        self.send_response(200)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(data)))
        self.send_header('ETag', etag)
        if packed is not None:
            self.send_header('Vary', 'Accept-Encoding')
        if gzipped:
            self.send_header('Content-Encoding', 'gzip')
        self.caching(immutable)
        self.end_headers()
        if with_body:
            self.wfile.write(data)

    def caching(self, immutable):
        self.send_header('Cache-Control', 'public, max-age=31536000, immutable' if immutable else 'no-cache')

    def list_directory(self, path):
        self.send_error(404)
        return None

    def end_headers(self):
        self.send_header('X-Content-Type-Options', 'nosniff')
        super().end_headers()


class Server(ThreadingHTTPServer):
    # Tailscale Serve multiplexes a browser's parallel requests (xyscreen loads ~15 ES modules at
    # once) into a burst of backend connections; the default backlog of 5 refused them (502s).
    request_queue_size = 128
    daemon_threads = True


if __name__ == '__main__':
    Server(('127.0.0.1', int(sys.argv[2]) if len(sys.argv) > 2 else 4861), Handler).serve_forever()
