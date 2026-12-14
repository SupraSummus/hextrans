#!/usr/bin/env python3
"""Measure what a patch to upstream Simutrans costs in speed.

See documentation/perf-testing.md for why it measures this way.

Usage (from the hextrans repo root; upstream is the `simutrans` branch):
    tools/bench_upstream/run.py prepare simutrans ../bench-base
    tools/bench_upstream/run.py prepare simutrans ../bench-new --patch my.patch
    tools/bench_upstream/run.py world ../bench-base             # once, ~10 min
    tools/bench_upstream/run.py route ../bench-base ../bench-new
    tools/bench_upstream/run.py callgrind ../bench-base ../bench-new
    tools/bench_upstream/run.py steps ../bench-base ../bench-new

prepare  checks REV out into a new worktree DIR, applies bench.patch (the
         BENCH_* hooks in simmain.cc) and any --patch, builds it as upstream's
         Linux nightly does (Release, -O3) without graphics, and fetches pak64.
world    builds the benchmark world with DIR's binary: a flat SIZE x SIZE map,
         then scenario.nut lays a road grid with a stop at every crossing, bus
         routes along every road and cities over the grid, and runs it to
         --until so the cities grow.  The save is shared by all trees.
route    times haltestelle_t::search_route alone on the saved world: fixed
         queries, both trees alternately, --reps runs each.  The checksum of
         the routes found must match, or the trees did different work.
callgrind  counts instructions, simulated cache misses and branch mispredicts
         inside search_route, once per tree.  Deterministic, about 80x slower.
steps    runs the whole simulation for a fixed number of steps, without the
         fast-forward pacing.  Noisy: see the doc.

Data (saves, settings) live in --data, default build/bench-upstream/.
"""
import argparse
import os
import re
import shutil
import statistics
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent


def binary(tree):
    exe = Path(tree) / "build-perf" / "simutrans" / "simutrans"
    if not exe.is_file():
        sys.exit("%s not built; run prepare first" % exe)
    return exe


def run_engine(tree, data, args, env=(), wrapper=()):
    """Runs the engine of `tree` from its simutrans/ dir; returns stderr+stdout."""
    env = dict(os.environ, HOME=str(data), SDL_VIDEODRIVER="dummy", **dict(env))
    cmd = list(wrapper) + [str(binary(tree)), "-use_workdir", "-objects", "pak",
                           "-nosound", "-nomidi"] + list(args)
    out = subprocess.run(cmd, cwd=Path(tree) / "simutrans", env=env, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, text=True, errors="replace")
    return out.stdout


def bench_line(out, what):
    for line in out.splitlines():
        if line.startswith("BENCH " + what):
            return dict(kv.split("=", 1) for kv in line.split() if "=" in kv)
    sys.exit("no 'BENCH %s' line; engine output ends:\n%s" % (what, "\n".join(out.splitlines()[-20:])))


def prepare(a):
    tree = Path(a.dir).resolve()
    if not tree.exists():
        subprocess.check_call(["git", "worktree", "add", "--detach", str(tree), a.rev], cwd=ROOT)
        for patch in [HERE / "bench.patch"] + [Path(p).resolve() for p in a.patch]:
            subprocess.check_call(["git", "apply", str(patch)], cwd=tree)
    subprocess.check_call(["cmake", "-S", ".", "-B", "build-perf", "-DCMAKE_BUILD_TYPE=Release",
                           "-DSIMUTRANS_BACKEND=none"], cwd=tree, stdout=subprocess.DEVNULL)
    subprocess.check_call(["cmake", "--build", "build-perf", "-j", str(os.cpu_count() or 1),
                           "--target", "simutrans"], cwd=tree)
    pak = tree / "simutrans" / "pak"
    if not pak.exists():
        subprocess.check_call(["../tools/get_pak.sh", "pak64"], cwd=tree / "simutrans")


def world(a):
    data = Path(a.data).resolve()
    scen = Path(a.dir).resolve() / "simutrans" / "pak" / "scenario" / "bench"
    scen.mkdir(parents=True, exist_ok=True)
    shutil.copy(HERE / "scenario.nut", scen / "scenario.nut")
    save = data / "simutrans" / "save" / "bench-world.sve"
    save.parent.mkdir(parents=True, exist_ok=True)
    out = run_engine(a.dir, data, ["-debug", "2"],
                     env={"BENCH_SIZE": str(a.size), "BENCH_EMPTY_SAVE": str(scen / "bench-empty.sve")})
    bench_line(out, "saved")
    out = run_engine(a.dir, data, ["-debug", "2", "-scenario", "bench", "-until", a.until],
                     env={"BENCH_SAVE": str(save)})
    for line in out.splitlines():
        if "BENCH:" in line:
            print(line.split("\t")[-1])
    bench_line(out, "saved")
    print("saved", save)


def paired(a, what, env, keys):
    data = Path(a.data).resolve()
    trees = [a.a, a.b]
    rows = [[], []]
    for rep in range(a.reps):
        for i in (0, 1) if rep % 2 == 0 else (1, 0):
            out = run_engine(trees[i], data, ["-debug", "1", "-load", "bench-world.sve"], env=env)
            r = bench_line(out, what)
            rows[i].append(r)
            print("rep %d %s %-30s cpu_ms=%s %s" % (rep, "AB"[i], trees[i], r["cpu_ms"],
                                                  " ".join("%s=%s" % (k, r[k]) for k in keys)), flush=True)
    base, new = ([int(r["cpu_ms"]) for r in row] for row in rows)
    ratios = [n / b for b, n in zip(base, new)]
    print("cpu_ms median: %s %d, %s %d" % (a.a, statistics.median(base), a.b, statistics.median(new)))
    print("B/A per pair: %s; median %.4f" % (" ".join("%.3f" % r for r in ratios), statistics.median(ratios)))
    return rows


def route(a):
    rows = paired(a, "route", {"BENCH_ROUTE": str(a.queries)}, ["sum"])
    sums = {r["sum"] for row in rows for r in row}
    if len(sums) != 1:
        sys.exit("route checksums differ (%s): the trees did different work" % ", ".join(sorted(sums)))


def steps(a):
    paired(a, "steps", {"BENCH_STEPS": str(a.steps)}, ["seed"])


def callgrind(a):
    data = Path(a.data).resolve()
    for tree in (a.a, a.b):
        out_file = data / ("callgrind-%s.out" % Path(tree).name)
        out = run_engine(tree, data, ["-debug", "1", "-load", "bench-world.sve"],
                         env={"BENCH_ROUTE": str(a.queries)},
                         wrapper=["valgrind", "--tool=callgrind", "--collect-atstart=no",
                                  "--toggle-collect=haltestelle_t::search_route(*",
                                  "--cache-sim=yes", "--branch-sim=yes",
                                  "--callgrind-out-file=%s" % out_file])
        print("==", tree, "sum=" + bench_line(out, "route")["sum"])
        for line in out.splitlines():
            if re.search(r"== (I +refs|D +refs|D1 +misses|LL misses|Branches|Mispredicts):", line):
                print(line.split("== ", 1)[1])


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--data", default=str(ROOT / "build" / "bench-upstream"))
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("prepare")
    p.add_argument("rev")
    p.add_argument("dir")
    p.add_argument("--patch", action="append", default=[])
    p = sub.add_parser("world")
    p.add_argument("dir")
    p.add_argument("--size", type=int, default=384)
    p.add_argument("--until", default="1931.1", help="YEAR.MONTH to grow the world to")
    for name in ("route", "steps", "callgrind"):
        p = sub.add_parser(name)
        p.add_argument("a")
        p.add_argument("b")
        p.add_argument("--reps", type=int, default=8)
        p.add_argument("--queries", type=int, default=2000 if name == "callgrind" else 200000)
        p.add_argument("--steps", type=int, default=5000)
    a = ap.parse_args()
    {"prepare": prepare, "world": world, "route": route, "steps": steps, "callgrind": callgrind}[a.cmd](a)


if __name__ == "__main__":
    main()
