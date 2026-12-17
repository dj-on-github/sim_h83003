#!/usr/bin/env python3
"""Tests for stitch_stats, on small files made here: the real designs are
copyrighted by others and are not in the repository.

    python3 bernina_artista180/test_stitch_stats.py
"""

import contextlib
import importlib.util
import io
import os
import struct
import tempfile
import unittest
from importlib.machinery import SourceFileLoader

HERE = os.path.dirname(os.path.abspath(__file__))
_loader = SourceFileLoader("stitch_stats", os.path.join(HERE, "stitch_stats"))
_spec = importlib.util.spec_from_loader("stitch_stats", _loader)
tool = importlib.util.module_from_spec(_spec)
_loader.exec_module(tool)


def text(s):
    return bytes([len(s)]) + s.encode()


def pes(stitches, palette, threads=None):
    """A version 1 file, or version 6 with [threads]: (number, name, brand)."""
    head = b"\x01\x00\x01\x00"
    if threads is not None:
        head = (b"\x01\x0002" + text("design") + text("") * 4 + bytes(36)
                + text("") + bytes(24) + bytes(6)
                + struct.pack("<H", len(threads)))
        for number, name, brand in threads:
            head += text(number) + bytes(8) + text(name) + text(brand) + b"\0"
    pec = bytearray(532)
    pec[48] = len(palette) - 1
    pec[49:49 + len(palette)] = bytes(palette)
    version = b"0001" if threads is None else b"0060"
    return (b"#PES" + version + struct.pack("<I", 12 + len(head)) + head
            + bytes(pec) + stitches + b"\xFF")


class StitchStats(unittest.TestCase):
    def run_on(self, name, data):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, name)
            with open(path, "wb") as f:
                f.write(data)
            out, err = io.StringIO(), io.StringIO()
            with contextlib.redirect_stdout(out), \
                    contextlib.redirect_stderr(err):
                code = tool.main([path])
        return code, out.getvalue(), err.getvalue()

    # 3-4-5 triangles, so the lengths are whole.
    PEC = (b"\x90\x64\x90\x64"          # jump 100, 100
           b"\x00\x00\x03\x04"          # on the spot; 0.5 mm
           b"\xA0\x64\xA0\x64\x00\x00"  # trim and travel; on the spot
           b"\x7D\x7C"                  # -3, -4: 0.5 mm
           b"\xFE\xB0\x01"
           b"\x00\x00\x80\x1E\x80\x28")  # one; 30, 40 in the long form: 5 mm

    def test_pes_palette(self):
        code, out, _ = self.run_on("a.pes", pes(self.PEC, [5, 20]))
        self.assertEqual(code, 0)
        self.assertIn("Stitches:        6\n", out)
        self.assertIn("Colour groups:   2\n", out)
        self.assertIn("1: Red (Brother palette), 4 stitches", out)
        self.assertIn("2: Black (Brother palette), 2 stitches", out)
        self.assertIn("Shortest stitch: 0.50 mm\n", out)
        self.assertIn("Longest stitch:  5.00 mm\n", out)

    def test_pes_thread_names(self):
        _, out, _ = self.run_on("a.PES", pes(self.PEC, [5, 20], [
            ("1166", "Hanukkah Blue", "MA Rayon"), ("1037", "", "MA Rayon")]))
        self.assertIn("1: Hanukkah Blue, 4", out)
        self.assertIn("2: MA Rayon 1037, 2", out)

    def test_broken_thread_list_falls_back_to_the_palette(self):
        data = bytearray(pes(self.PEC, [5, 20], [("1", "Puce", "X")] * 2))
        data[data.index(b"\x04Puce")] = 0xFF
        _, out, _ = self.run_on("a.pes", bytes(data))
        self.assertIn("Red (Brother palette)", out)

    def test_empty_group_is_not_counted_and_keeps_names_in_step(self):
        _, out, _ = self.run_on("a.pes", pes(
            b"\x00\x00\x01\x00\xFE\xB0\x02\xFE\xB0\x01\x00\x00", [5, 2, 20]))
        self.assertIn("Colour groups:   2\n", out)
        self.assertIn("2: Black", out)
        self.assertNotIn("Blue", out)

    def test_exp(self):
        code, out, _ = self.run_on("a.exp", (
            b"\x80\x04\x64\x64"         # move
            b"\x00\x00\x03\x04\x00\x00"  # three stitches, the last on the spot
            b"\x80\x80\x07\x00"         # cut
            b"\x01\x01"
            b"\x80\x01\x00\x00"         # change of thread
            b"\x00\x00\xE2\xD8"))       # -30, -40
        self.assertEqual(code, 0)
        self.assertIn("Stitches:        6\n", out)
        self.assertIn("Colour groups:   2\n", out)
        self.assertIn("none in the file", out)
        self.assertIn("Shortest stitch: 0.00 mm (1 on the spot; the next "
                      "shortest is 0.50 mm)", out)
        self.assertIn("Longest stitch:  5.00 mm", out)

    def test_errors(self):
        for name, data in (("a.pes", b"hello"), ("a.pes", b"#PES0001"),
                           ("a.pes", pes(b"", [1])), ("a.exp", b""),
                           ("a.pes", pes(b"", [1])[:-1] + b"\x00"),
                           ("a.exp", b"\x80\x33\x00\x00"), ("a.dst", b"x")):
            code, out, err = self.run_on(name, data)
            self.assertEqual((code, out), (1, ""), (name, data[:8]))
            self.assertTrue(err.startswith("stitch_stats: "))


if __name__ == "__main__":
    unittest.main()
