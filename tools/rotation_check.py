#!/usr/bin/env python3
"""Builds each scene of src/simutrans/world/rotation_check.cc in the six
60-degree rotations of a flat hexagon and checks the worlds are rotations
of each other.

Run from anywhere:  python3 tools/rotation_check.py
Needs a built simutrans (build/, build-headless/ or ./sim) and pak64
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

SUMMARY = re.compile(r"rotationcheck: (\d+) scenes, (\d+) problems")
SCENE = re.compile(r"rotationcheck: scene (.+): (\d+) problems$", re.MULTILINE)

# Scenes known to fail, each with its TODO.md entry.
# The check fails when one of them passes, so the list stays current.
PENDING = {
    # TODO.md -> "Way builder routes depend on the rotation of the map"
    "way off the axes",
}


def find_simutrans():
    for candidate in (ROOT / "build-headless" / "simutrans" / "simutrans",
                      ROOT / "build" / "simutrans" / "simutrans",
                      ROOT / "sim"):
        if candidate.is_file() and os.access(candidate, os.X_OK):
            return candidate
    sys.exit("no simutrans binary found; build with cmake or autoconf first")


def rotation_check(timeout=300):
    """Runs the hook; returns its output."""
    # a fresh user dir, else the engine loads the last run's autosave
    tmp = Path(tempfile.mkdtemp(prefix="rotation-check-"))
    try:
        (tmp / "simuconf.tab").write_text("autosave = 0\n")
        env = os.environ.copy()
        env.setdefault("SDL_VIDEODRIVER", "dummy")
        proc = subprocess.Popen(
            [str(find_simutrans()),
             "-set_basedir", str(ROOT / "simutrans"), "-set_userdir", str(tmp),
             "-objects", "pak", "-lang", "en", "-nomidi", "-nosound", "-mute",
             "-debug", "2", "-flatmap", "9,9,9", "-rotationcheck"],
            env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        try:
            out, _ = proc.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            proc.kill()
            out, _ = proc.communicate()
        return out
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


class RotationCheck(unittest.TestCase):
    def test_scenes_turn_with_the_world(self):
        out = rotation_check()
        summary = SUMMARY.search(out)
        if not summary:
            sys.stderr.write(out[-3000:])
        self.assertTrue(summary, "no rotationcheck summary")
        problems = {name: int(n) for name, n in SCENE.findall(out)}
        self.assertEqual(len(problems), int(summary.group(1)))
        self.assertTrue(PENDING <= problems.keys(), "pending scene not built")
        for name, n in problems.items():
            with self.subTest(scene=name):
                if name in PENDING:
                    self.assertGreater(n, 0, "passes now: drop it from PENDING")
                else:
                    self.assertEqual(n, 0, "\n".join(
                        line for line in out.splitlines()
                        if line.startswith(f"rotationcheck: {name} step ")))


if __name__ == "__main__":
    unittest.main()
