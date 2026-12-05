"""HTTP contract for the personal builder: python3 tools/test_serve_site.py."""
import gzip
import http.client
import importlib.util
from pathlib import Path
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch


class SiteTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.site = Path(cls.temp.name) / 'site'
        cls.site.mkdir()
        (cls.site / 'assets').mkdir()
        (cls.site / 'screen').mkdir()
        cls.body = b'{"machines":[' + b'"example",' * 2000 + b'"last"]}'
        (cls.site / 'kit.json').write_bytes(cls.body)
        (cls.site / 'index.html').write_text('builder')
        (cls.site / 'assets/app-hash.js').write_text('const app = 1;')
        (cls.site / 'screen/index.html').write_text('screen')
        (cls.site.parent / 'private.txt').write_text('must stay private')
        (cls.site / 'assets/leak').symlink_to(cls.site.parent / 'private.txt')
        spec = importlib.util.spec_from_file_location('site_server', Path(__file__).resolve().parents[1] / 'bin/serve-site.py')
        cls.module = importlib.util.module_from_spec(spec)
        with patch.object(sys, 'argv', ['serve-site.py', str(cls.site)]):
            spec.loader.exec_module(cls.module)
        cls.server = cls.module.Server(('127.0.0.1', 0), cls.module.Handler)
        cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.thread.start()

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()
        cls.thread.join()
        cls.temp.cleanup()

    def request(self, path, headers=None, method='GET'):
        conn = http.client.HTTPConnection(*self.server.server_address, timeout=3)
        try:
            conn.request(method, path, headers=headers or {})
            res = conn.getresponse()
            return res.status, dict(res.getheaders()), res.read()
        finally:
            conn.close()

    def test_gzip_and_revalidation(self):
        status, headers, body = self.request('/kit.json', {'Accept-Encoding': 'gzip'})
        self.assertEqual(status, 200)
        self.assertEqual(gzip.decompress(body), self.body)
        self.assertLess(len(body), len(self.body))
        self.assertEqual(headers['Cache-Control'], 'no-cache')
        self.assertEqual(headers['Vary'], 'Accept-Encoding')
        status, cached, body = self.request('/kit.json', {'If-None-Match': headers['ETag']})
        self.assertEqual(status, 304)
        self.assertEqual(body, b'')
        self.assertEqual(cached['Vary'], 'Accept-Encoding')
        self.assertEqual(cached['ETag'], headers['ETag'])

    def test_identity_and_head(self):
        status, headers, body = self.request('/kit.json', {'Accept-Encoding': 'gzip;q=0'})
        self.assertEqual(status, 200)
        self.assertNotIn('Content-Encoding', headers)
        self.assertEqual(body, self.body)
        status, headers, body = self.request('/kit.json', method='HEAD')
        self.assertEqual(status, 200)
        self.assertEqual(body, b'')
        self.assertEqual(int(headers['Content-Length']), len(self.body))

    def test_asset_cache_and_fresh_release_validator(self):
        status, headers, _ = self.request('/assets/app-hash.js')
        self.assertEqual(status, 200)
        self.assertIn('immutable', headers['Cache-Control'])
        before = self.module.entry(self.site / 'kit.json')[0]
        # Each release is a fresh directory and process; changed content has a new tag.
        changed = self.site / 'changed.json'
        changed.write_bytes(self.body + b'\n')
        self.assertNotEqual(before, self.module.entry(changed)[0])
        self.assertEqual(self.request('/kit.json', {'If-None-Match': '"older"'})[0], 200)

    def test_only_public_assets_and_screen_are_served(self):
        self.assertEqual(self.request('/screen')[0], 301)
        self.assertEqual(self.request('/screen/')[2], b'screen')
        for path in ['/private.txt', '/assets/../private.txt', '/assets/%2e%2e/%2e%2e/private.txt', '/assets/leak', '/assets/']:
            self.assertEqual(self.request(path)[0], 404, path)


if __name__ == '__main__':
    unittest.main()
