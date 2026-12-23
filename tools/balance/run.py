#!/usr/bin/env python3
"""Compare the proportions of the hex worlds with those of upstream's.

documentation/balance.md says what the numbers mean.

Usage (from the hextrans repo root; upstream is the `simutrans` branch):
    tools/balance/run.py prepare simutrans ../bal-sq --pak UPSTREAM_PAK128
    tools/balance/run.py prepare HEAD ../bal-hex --pak HEXTRANS_PAK128
    tools/balance/run.py compare ../bal-sq ../bal-hex --citizens 2500

prepare  checks REV out into a new worktree DIR, puts hook.cc into it,
         builds it without graphics and copies the pak128 directory in.
         Both paksets are the nightly releases simupak128-nightly.zip of
         simutrans/pak128 and SupraSummus/hextrans-pak128.
compare  generates the default map of each engine (256 x 256 against the
         150 x 150 x 150 hexagon, as many tiles) with cities of one size,
         and prints the means over the seeds and their ratio
         with its standard error.  About two seconds a map.
"""
import argparse
import math
import os
import shutil
import statistics as st
import subprocess
import sys
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
COVERAGE = 2  # station_coverage of pak128


def is_hex(tree):
    return (Path(tree) / "src/simutrans/dataobj/map_shape.h").is_file()


def replace_once(path, old, new):
    text = path.read_text()
    if text.count(old) != 1:
        sys.exit("%s: expected once: %s" % (path, old))
    path.write_text(text.replace(old, new))


def prepare(a):
    tree = Path(a.dir).resolve()
    subprocess.check_call(["git", "worktree", "add", "--detach", str(tree), a.rev], cwd=ROOT)
    main = tree / "src/simutrans/simmain.cc"
    shutil.copy(HERE / "hook.cc", main.parent / "balance_hook.cc")
    replace_once(main, "\nint simu_main(int argc, char** argv)\n{",
                 '\n%s#include "balance_hook.cc"\nint simu_main(int argc, char** argv)\n{'
                 % ("#define BALANCE_HEX\n" if is_hex(tree) else ""))
    replace_once(main, "welt->init(&sets,0);",
                 "const bool balance = balance_setup(sets);\nwelt->init(&sets,0);\n"
                 "if(  balance  ) { balance_dump(welt); fflush(stdout); _exit(0); }")
    # cities of one size, or a few large ones decide the mean
    replace_once(tree / "src/simutrans/world/simworld.cc",
                 "const sint32 citizens = (2500l * new_mean_citizen_count) /(simrand(20000)+100);",
                 "const sint32 citizens = new_mean_citizen_count;")
    subprocess.check_call(["cmake", "-S", ".", "-B", "build-balance", "-DCMAKE_BUILD_TYPE=Release",
                           "-DSIMUTRANS_BACKEND=none"], cwd=tree, stdout=subprocess.DEVNULL)
    subprocess.check_call(["cmake", "--build", "build-balance", "-j", str(os.cpu_count() or 1),
                           "--target", "simutrans"], cwd=tree)
    shutil.copytree(a.pak, tree / "simutrans" / "pak128")


def generate(tree, a, seed):
    user = tree / "build-balance" / ("user-%d" % seed)
    user.mkdir(exist_ok=True)
    side = 150 if is_hex(tree) else 256
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", XDG_DATA_HOME=str(user), HOME=str(user),
               BALANCE="%d %d %d %d %d %d" % (side, seed, a.cities, a.citizens, a.factories, a.year))
    out = subprocess.run([str(tree / "build-balance/simutrans/simutrans"), "-set_basedir", str(tree / "simutrans"),
                          "-set_userdir", str(user), "-objects", "pak128", "-lang", "en", "-nosound", "-nomidi"],
                         env=env, capture_output=True, text=True, errors="replace", timeout=300)
    lines = out.stdout.splitlines()
    if not lines or lines[-1] != "end":
        sys.exit("%s, seed %d: no world\n%s" % (tree, seed, out.stderr[-2000:]))
    world = defaultdict(list)
    for line in lines:
        kind, *numbers = line.split()
        if all(n.lstrip("-").isdigit() for n in numbers):
            world[kind].append(tuple(map(int, numbers)))
    return measure(world, is_hex(tree))


def measure(world, hexagonal):
    """The proportions of one world, {name: number}."""
    def offset(a, b):
        return a[0] - b[0], a[1] - b[1]

    def paid(a, b):  # koord_distance
        q, r = offset(a, b)
        return max(abs(q), abs(r), abs(q + r)) if hexagonal else abs(q) + abs(r)

    def straight(a, b):
        q, r = offset(a, b)
        return math.sqrt(q * q + r * r + (q * r if hexagonal else 0))

    def shortest(a, b):  # shortest_distance, which weighs the destinations
        if hexagonal:
            return paid(a, b)
        low, high = sorted(map(abs, offset(a, b)))
        return high - low + (low * 181 + 64) // 128

    size = range(-COVERAGE, COVERAGE + 1)
    coverage = [(x, y) for x in size for y in size if not hexagonal or abs(x + y) <= COVERAGE]
    m = {}
    cities, roads = world["city"], {r[:2]: r[2] for r in world["road"]}
    people = sum(c[2] for c in cities)

    height = {t[:2]: t[2] for t in world["land"]}
    steps = [(1, 0), (0, 1)] + ([(1, -1)] if hexagonal else [])
    m["climb per tile"] = st.mean(abs(height[x + dx, y + dy] - h) for (x, y), h in height.items()
                                  for dx, dy in steps if (x + dx, y + dy) in height)

    houses = defaultdict(dict)  # town: {first tile: (passengers, tiles)}
    for x, y, fx, fy, town, passengers in world["house"]:
        houses[town].setdefault((fx, fy), (passengers, []))[1].append((x, y))
    house_tiles = len(world["house"])
    streets = sum(1 for sidewalk in roads.values() if sidewalk)
    m["people per town tile"] = people / (house_tiles + streets)
    m["street per house tile"] = streets / house_tiles
    m["passengers per 1000 people"] = 1000 * sum(h[0] for t in houses.values() for h in t.values()) / people

    # stops on the town's roads, the best first, until 80% of the passengers have one
    served = stops = 0
    for town in houses.values():
        at = {tile: first for first, (_, tiles) in town.items() for tile in tiles}
        reach = defaultdict(set)
        for (x, y), first in at.items():
            for dx, dy in coverage:
                if (x + dx, y + dy) in roads:
                    reach[x + dx, y + dy].add(first)
        total = sum(h[0] for h in town.values())
        left, got = set(town), 0
        while got < 0.8 * total and reach:
            gain, stop = max((sum(town[f][0] for f in firsts & left), stop) for stop, firsts in reach.items())
            if not gain:
                break
            got += gain
            stops += 1
            left -= reach[stop]
        served += got
    m["passengers per stop"] = served / stops
    m["stops per 1000 people"] = 1000 * stops / people

    locality = world["locality"][0][0]
    weight = trip = 0
    for a in cities:
        w = [b[2] * locality / (locality + max(4, shortest(a, b))) for b in cities]
        for b, wb in zip(cities, w):
            if a is not b:
                weight += a[2] * wb / sum(w)
                trip += a[2] * wb / sum(w) * paid(a, b)
    m["passenger trip, paid"] = trip / weight
    m["town to town, straight"] = st.mean(straight(a, b) for a in cities for b in cities if a is not b)
    links = [(k[:2], k[2:]) for k in world["link"]]
    m["factories"] = len(world["factory"])
    m["links per factory"] = len(links) / len(world["factory"])
    m["factory link, paid"] = st.mean(paid(*k) for k in links)
    m["factory link, straight"] = st.mean(straight(*k) for k in links)
    return m


def compare(a):
    trees = [Path(t).resolve() for t in (a.square, a.hexagonal)]
    with ThreadPoolExecutor(a.jobs) as pool:
        square, hexagonal = [list(runs) for runs in
                             [pool.map(lambda s, t=t: generate(t, a, s), range(1, a.seeds + 1)) for t in trees]]
    for name in square[0]:
        x, y = [w[name] for w in square], [w[name] for w in hexagonal]
        ratio = st.mean(y) / st.mean(x)
        error = ratio * math.hypot(*(st.stdev(v) / st.mean(v) / math.sqrt(len(v)) for v in (x, y)))
        print("%-28s%10.2f%10.2f   x%.2f +-%.2f" % (name, st.mean(x), st.mean(y), ratio, error))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(required=True)
    s = sub.add_parser("prepare")
    s.add_argument("rev")
    s.add_argument("dir")
    s.add_argument("--pak", required=True, help="unpacked pak128 directory")
    s.set_defaults(run=prepare)
    s = sub.add_parser("compare")
    s.add_argument("square")
    s.add_argument("hexagonal")
    s.add_argument("--seeds", type=int, default=6, help="at least 2")
    s.add_argument("--cities", type=int, default=16)
    s.add_argument("--citizens", type=int, default=2500, help="of every city")
    s.add_argument("--factories", type=int, default=40)
    s.add_argument("--year", type=int, default=1930)
    s.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    s.set_defaults(run=compare)
    a = p.parse_args()
    a.run(a)


if __name__ == "__main__":
    main()
