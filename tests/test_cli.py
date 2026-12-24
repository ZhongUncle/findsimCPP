"""Offline CLI regression tests using only generated images."""

import os
from pathlib import Path
import selectors
import struct
import subprocess
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / "findsim"


def png(rgb):
    def chunk(kind, data):
        return (struct.pack(">I", len(data)) + kind + data
                + struct.pack(">I", zlib.crc32(kind + data)))

    header = struct.pack(">IIBBBBB", 16, 16, 8, 2, 0, 0, 0)
    pixels = (b"\0" + bytes(rgb) * 16) * 16
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))


class FindsimTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(dir=ROOT / "tmp")
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.cache = self.folder / ".vectors.db"
        self.a = self.folder / "a.png"
        self.b = self.folder / "b.PNG"
        for image in (self.a, self.b):
            image.write_bytes(png((255, 0, 0)))

    def cli(self, *args, answer="n", code=0):
        result = subprocess.run([EXE, *args], cwd=self.folder, text=True,
                                input=answer + "\n", capture_output=True, timeout=30)
        self.assertEqual(result.returncode, code, result.stderr + result.stdout)
        return result.stdout

    def test_options_do_not_scan(self):
        self.assertIn("Usage", self.cli("-h"))
        self.assertIn("用法", self.cli("--help", "--lang", "zh"))
        version = (ROOT / "VERSION").read_text().strip()
        info = self.cli("--version").splitlines()
        self.assertEqual(info[0], f"findsim {version}")
        self.assertIn("findsimCPP by ZhongUncle | https://github.com/ZhongUncle/findsimCPP", info)
        source = "Source ID: urn:uuid:f883d68e-31cb-4a08-a477-2bc4f01b64dc"
        self.assertIn(source, info)
        self.assertIn(source, (ROOT / "NOTICE").read_text().splitlines())
        self.assertIn("License: Apache-2.0", info)
        for args in [("-i",), ("-i", "--dry-run"), ("--lang", "xx"), ("--typo",)]:
            self.cli(*args, code=2)
        self.assertFalse(self.cache.exists())

    def test_dry_run_crosses_checkpoint(self):
        for i in range(99):
            (self.folder / f"{i}.png").write_bytes(self.a.read_bytes())
        out = self.cli("-i", ".", "--dry-run", answer="yes")
        self.assertIn("Images processed: 100", out)
        self.assertNotIn("y/N", out)
        self.assertEqual(len(list(self.folder.iterdir())), 101)
        self.assertFalse(self.cache.exists())

    def test_existing_cache_is_read_only(self):
        self.cli()
        before = self.cache.stat()
        self.b.write_bytes(png((0, 0, 255)))
        out = self.cli("--lang", "zh", "--dry-run")
        self.assertIn("未找到重复文件", out)
        after = self.cache.stat()
        self.assertEqual((before.st_ino, before.st_mtime_ns), (after.st_ino, after.st_mtime_ns))

    def test_same_name_replacement(self):
        self.cli()
        old = self.b.stat()
        self.b.write_bytes(png((0, 0, 255)))
        os.utime(self.b, ns=(old.st_atime_ns, old.st_mtime_ns))
        self.assertIn("No similar images", self.cli(answer="yes"))
        self.assertTrue(self.b.exists())

    def test_confirmation_and_cache_update(self):
        for answer in ("", "Y", "YES", "yes "):
            self.assertIn('Keep: "a.png"', self.cli(answer=answer))
            self.assertTrue(self.b.exists())
        self.cli(answer="yes")
        self.assertTrue(self.a.exists())
        self.assertFalse(self.b.exists())
        self.assertIn("Cached records loaded: 1", self.cli())

    def test_change_after_preview(self):
        with subprocess.Popen([EXE], cwd=self.folder, stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE) as proc:
            try:
                with selectors.DefaultSelector() as selector:
                    selector.register(proc.stdout, selectors.EVENT_READ)
                    output = b""
                    while b"(y/N)" not in output:
                        self.assertTrue(selector.select(10), "No prompt")
                        data = os.read(proc.stdout.fileno(), 4096)
                        self.assertTrue(data, "Unexpected exit")
                        output += data
                self.a.write_bytes(png((0, 0, 255)))
                proc.communicate(b"y\n", timeout=10)
                self.assertEqual(proc.returncode, 1)
                self.assertTrue(self.b.exists())
            finally:
                if proc.poll() is None:
                    proc.kill()

    def test_cache_link_is_rejected(self):
        self.cache.symlink_to(self.a)
        self.cli(code=1)
        self.assertTrue(self.cache.is_symlink())
        self.assertEqual(self.a.read_bytes(), self.b.read_bytes())

    def test_invalid_cache_and_invalid_image(self):
        self.cache.touch()
        (self.folder / "broken.png").touch()
        self.assertIn("Features computed: 2", self.cli())
        self.assertIn("Cached records loaded: 2", self.cli())

    def test_nonrecursive_and_escaped_names(self):
        nested = self.folder / "nested"
        nested.mkdir()
        self.b.rename(nested / self.b.name)
        (self.folder / "link.png").symlink_to(self.a)
        self.assertIn("Fewer than two", self.cli())
        (self.folder / "line\n\x1b.png").write_bytes(self.a.read_bytes())
        self.assertIn(r"line\x0A\x1B.png", self.cli())


if __name__ == "__main__":
    unittest.main()
