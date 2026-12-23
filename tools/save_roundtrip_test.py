#!/usr/bin/env python3
"""Saves a generated map, loads it back and checks the terrain is unchanged,
and that a full turn of the map changes no slot of the vertex grid.

Drives the engine's -mapstats hook with -saveroundtrip (simmain.cc says what it compares).

Run from anywhere:  python3 tools/save_roundtrip_test.py
Needs a built simutrans (build/, build-headless/ or ./sim) and a pakset
in simutrans/pak.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

SIZE = 64
SEED = 1  # a 64x64 map with both sea and land

SUMMARY = re.compile(r"roundtrip: (\d+) corners off their natural height, (\d+) fields, (\d+) mismatches")
TURN = re.compile(r"roundtrip: (\d+) height slots changed by a full turn")
WATER = re.compile(r"mapstats: climate water (\d+)")


def find_simutrans():
    for candidate in (ROOT / "build-headless" / "simutrans" / "simutrans",
                      ROOT / "build" / "simutrans" / "simutrans",
                      ROOT / "sim"):
        if candidate.is_file() and os.access(candidate, os.X_OK):
            return candidate
    sys.exit("no simutrans binary found; build with cmake or autoconf first")


def roundtrip(seed, timeout=300):
    """Runs the hook; returns its output."""
    tmp = Path(tempfile.mkdtemp(prefix="save-roundtrip-"))
    try:
        (tmp / "simuconf.tab").write_text(
            "frames_per_second = 100\nfast_forward_frames_per_second = 100\nautosave = 0\n")
        env = os.environ.copy()
        env.setdefault("SDL_VIDEODRIVER", "dummy")
        proc = subprocess.Popen(
            [str(find_simutrans()),
             "-set_basedir", str(ROOT / "simutrans"), "-set_userdir", str(tmp),
             "-objects", "pak", "-lang", "en", "-nomidi", "-nosound", "-mute",
             "-debug", "2", "-mapstats", str(SIZE), str(seed), "-saveroundtrip"],
            env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        # The hook quits on its own once the map is compared; a teardown
        # that hangs is not what this checks, so cut it off.
        try:
            out, _ = proc.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            proc.kill()
            out, _ = proc.communicate()
        return out
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


class SaveRoundtrip(unittest.TestCase):
    def test_terrain_survives_save_and_load(self):
        out = roundtrip(SEED)
        summary = SUMMARY.search(out)
        water = WATER.search(out)
        if not summary or not water:
            sys.stderr.write(out[-3000:])
        self.assertTrue(summary and water, "no roundtrip summary")
        off_natural, fields, mismatches = map(int, summary.groups())
        # the check rests on these
        self.assertGreater(int(water.group(1)), 0, "map without water")
        self.assertGreater(off_natural, 0, "no corner off its natural height")
        self.assertGreater(fields, 0)
        self.assertEqual(mismatches, 0, "\n".join(
            line for line in out.splitlines() if line.startswith("roundtrip: mismatch")))
        turn = TURN.search(out)
        self.assertTrue(turn, "no full turn")
        self.assertEqual(int(turn.group(1)), 0, "height slots changed by a full turn")


if __name__ == "__main__":
    unittest.main()
