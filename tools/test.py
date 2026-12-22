#!/usr/bin/env python3
"""Run the Simutrans automated-test scenario, optionally filtered to a subset.

Usage:
    tools/test.py                # run every test in tests/all_tests.nut
    tools/test.py halt           # run tests whose name contains "halt"
    tools/test.py halt terraform # OR-match: name contains "halt" OR "terraform"
    tools/test.py =test_dir_x    # exactly the test named test_dir_x
    tools/test.py --map          # the test_map_shape tests and the rotation
                                 # round trip on the W x H x D hexagon
                                 # fixture tests/empty-hex-9x7x5.sve
    tools/test.py --map FILE pat # tests matching pat on tests/FILE
    tools/test.py --rotate       # the suite on the map turned by 180 degrees
                                 # first; combines with --map and patterns
    tools/test.py --rotate=N     # the same, turned by N 60-degree steps
    tools/test.py --net [pat]    # the suite as a client of a second process
                                 # (tools/run-automated-tests.sh); combines
                                 # with patterns
    tools/test.py --pak128 tunnel  # on the hex pak128 instead of pak64;
                                 # part of the suite still needs pak64
                                 # (TODO.md, "Scenario suite on pak128")

First run downloads pak64 (~30 MB) into simutrans/pak/, or the pak128
nightly (~100 MB) into simutrans/pak128/; subsequent runs reuse it.
Other setup (sim symlink, simuconf, scenario symlink) is also
idempotent — anything already in place is left alone.

The engine's user dir ($XDG_DATA_HOME/simutrans) points into build/, so
the scenario and test-pak links belong to this checkout and runs in
parallel worktrees don't repoint each other's.

Requires the cmake build dir at build/ (the session-start hook configures it).
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
USER_DATA = ROOT / "build" / "test-data"
FILTER = ROOT / "tests" / "filter.nut"


PAK128_URL = ("https://github.com/SupraSummus/hextrans-pak128/releases/download/"
              "Nightly/simupak128-nightly.zip")


def ensure_pak(pakset):
    pak = ROOT / "simutrans" / pakset
    if pak.is_dir() and any(pak.iterdir()):
        return
    if pakset == "pak128":
        print("Fetching the pak128 nightly ...")
        with tempfile.TemporaryDirectory() as tmp:
            archive = Path(tmp) / "pak128.zip"
            subprocess.check_call(["curl", "-L", "--fail", "-o", str(archive), PAK128_URL])
            shutil.unpack_archive(archive, ROOT)  # holds simutrans/pak128/
        return
    print("Fetching pak64 ...")
    subprocess.check_call(["../tools/get_pak.sh", "pak64"], cwd=ROOT / "simutrans")


def ensure_simuconf():
    cfg = USER_DATA / "simutrans" / "simuconf.tab"
    if cfg.exists():
        return
    cfg.parent.mkdir(parents=True, exist_ok=True)
    cfg.write_text("frames_per_second = 100\nfast_forward_frames_per_second = 100\n"
                   # --net: no slack for a slow line, which every command would wait out
                   "server_frames_ahead = 1\nadditional_client_frames_behind = 0\n")


def ensure_scenario_link(pakset):
    link = USER_DATA / "simutrans" / "addons" / pakset / "scenario" / "automated-tests"
    target = ROOT / "tests"
    link.parent.mkdir(parents=True, exist_ok=True)
    if link.is_symlink() and Path(os.readlink(link)) == target:
        return
    if link.exists() or link.is_symlink():
        link.unlink()
    link.symlink_to(target, target_is_directory=True)


def ensure_sim_symlink():
    sim = ROOT / "sim"
    target = Path("build/simutrans/simutrans")
    if sim.is_symlink() and Path(os.readlink(sim)) == target:
        return
    if sim.exists() or sim.is_symlink():
        sim.unlink()
    sim.symlink_to(target)


def build():
    nproc = os.cpu_count() or 1
    subprocess.check_call(
        ["cmake", "--build", "build", "--target", "simutrans", "makeobj",
         "-j", str(nproc)],
        cwd=ROOT,
    )


def ensure_test_pak(pakset):
    """Bake `tests/test-pak/` into `test-pak.pak` in the addons of `pakset`.

    Carries descriptors with engine flags pak64 itself does not opt
    into (e.g. `has_double_slopes=1`), so scenario tests can exercise
    those code paths without waiting on a pakset commit. CI wires the
    same bake / link via .github/workflows/run-tests.yml.
    """
    pak_out = ROOT / "tests" / "test-pak" / "test-pak.pak"
    subprocess.check_call(
        [str(ROOT / "build" / "src" / "makeobj" / "makeobj"),
         "QUIET", "PAK", str(pak_out), str(pak_out.parent) + "/"],
    )
    addons_link = USER_DATA / "simutrans" / "addons" / pakset / "test-pak.pak"
    addons_link.parent.mkdir(parents=True, exist_ok=True)
    if (addons_link.is_symlink()
            and Path(os.readlink(addons_link)) == pak_out):
        return
    if addons_link.exists() or addons_link.is_symlink():
        addons_link.unlink()
    addons_link.symlink_to(pak_out)


def active_test_names():
    """Names of uncommented test functions listed in tests/all_tests.nut."""
    text = (ROOT / "tests" / "all_tests.nut").read_text()
    body = text.split("all_tests <- [", 1)[1].rsplit("]", 1)[0]
    return re.findall(r"^\s*([A-Za-z_]\w*)\s*,", body, re.MULTILINE)


HEX_MAP = "empty-hex-9x7x5.sve"


def write_filter(patterns, map_file=None, rotate=0):
    body = "test_filter_patterns <- [" + ", ".join(json.dumps(p) for p in patterns) + "]\n"
    body += "test_map_file <- " + (json.dumps(map_file) if map_file else "null") + "\n"
    body += f"test_rotate_map <- {rotate}\n"
    FILTER.write_text(body)


def main(argv):
    patterns = argv[1:]
    pakset = "pak"  # pak64
    if "--pak128" in patterns:
        patterns.remove("--pak128")
        pakset = "pak128"
    map_file = None
    # The scripts see the world as before the turn (script_api's
    # coordinate_transform_t), so every test doubles as a rotation test.
    rotate = 0
    for p in patterns:
        if p == "--rotate":
            rotate = 3
        elif p.startswith("--rotate="):
            rotate = int(p.split("=", 1)[1])
            if not 1 <= rotate <= 5:
                sys.exit("--rotate=N takes 1 to 5 steps")
    # --filter-only writes tests/filter.nut and stops, for CI, which runs
    # tools/run-automated-tests.sh on its own build
    filter_only = "--filter-only" in patterns
    patterns = [p for p in patterns
                if p != "--filter-only" and not p.startswith("--rotate")]
    if patterns and patterns[0] == "--map":
        # The suite's coordinates assume the 16x16 fixture; on another map
        # only the tests that read the shape from the settings make sense,
        # and the round trip, whose scene fits the hexagon.
        patterns = patterns[1:]
        map_file = HEX_MAP
        if patterns and patterns[0].endswith(".sve"):
            map_file = patterns.pop(0)
        if not (ROOT / "tests" / map_file).exists():
            sys.exit(f"no fixture tests/{map_file}")
        if not patterns:
            patterns = ["test_map_shape", "=test_world_rotate_roundtrip"]
    if "--net" in patterns:
        if map_file or rotate:
            sys.exit("--net plays on the server's map, as it is")
        patterns.remove("--net")
        map_file = "<attach>"
    if patterns:
        matches = [n for n in active_test_names()
                   if any(p == "=" + n or (not p.startswith("=") and p in n) for p in patterns)]
        if not matches:
            sys.exit(f"no active tests match {patterns}")
        print(f"{len(matches)} test(s) match: {', '.join(matches)}")
    if filter_only:
        write_filter(patterns, map_file, rotate)
        return
    ensure_pak(pakset)
    ensure_simuconf()
    ensure_scenario_link(pakset)
    ensure_sim_symlink()
    build()
    ensure_test_pak(pakset)
    write_filter(patterns, map_file, rotate)
    env = os.environ.copy()
    env["XDG_DATA_HOME"] = str(USER_DATA)
    env["PAKSET"] = pakset
    env.setdefault("SDL_VIDEODRIVER", "dummy")
    env.setdefault("ASAN_OPTIONS", "print_stacktrace=1 abort_on_error=1 detect_leaks=0")
    env.setdefault("UBSAN_OPTIONS", "print_stacktrace=1 abort_on_error=1")
    try:
        rc = subprocess.call(["tools/run-automated-tests.sh"], cwd=ROOT, env=env)
    finally:
        write_filter([])
    if rc != 0:
        print("FAILED. tail simutrans/output.log for details")
    sys.exit(rc)


if __name__ == "__main__":
    main(sys.argv)
