#!/usr/bin/env python3
"""Grow towns on a flat map and measure their streets.

    tools/city_streets.py [--pak pak128] [--rules FILE] [--pop N ...]
                          [--runs K] [--png OUT.png]

Founds a town per --pop value on a flat map, grows each by that many
citizens, and reads back every road tile (with its directions) and building
around it.  --runs repeats this, founding the towns in another order
with populations a few citizens apart,
so the numbers average over K x len(--pop) towns.  --rules replaces the pak's config/cityrules.tab.

Per town and in total it prints
  road share  road tiles / (road + building tiles),
  straight    road tiles that run straight through,
  dead ends   road tiles joined on one side only,
  unjoined    pairs of touching road tiles that are not joined,
  no road     building tiles that touch no road.
--png draws the towns of the first run: grey road tiles with their joins,
brown houses, red townhalls.

--pak names a directory under simutrans/ (a link to a built pakset works).
The headless build runs the game: cmake --build build-headless.
The flat map is generated once per pak (the -flatmap hook) and cached.
"""
import argparse
import math
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BINARY = ROOT / "build-headless" / "simutrans" / "simutrans"
CACHE = Path.home() / ".cache" / "hextrans-streets"
MAP_SIZE = 128
# 22 tiles from the centre on axes 120 deg apart, 44 from each other
SPOTS = [(86, 64), (42, 86), (64, 42)]
RADIUS = 22
NB = [(1, 0), (0, 1), (-1, 1), (-1, 0), (0, -1), (1, -1)]  # direction bit i

SCENARIO = r'''
map.file = "map.sve"
scenario.short_description = "city_streets"
scenario.author = "tools/city_streets.py"
scenario.version = "1"
function get_rule_text(pl)   { return "" }
function get_goal_text(pl)   { return "" }
function get_info_text(pl)   { return "" }
function get_result_text(pl) { return "" }
function is_tool_allowed(pl, tool_id, wt, name) { return true }
towns <- [%(towns)s]
town <- 0
row <- null
function start()
{
	// found them all first, so that a sprawling town cannot take another's ground
	foreach (t in towns) {
		local err = command_x(tool_add_city).work(player_x(1), coord3d(t[0], t[1], 0), "0")
		if (err != null) print("TOWN_ERROR " + t[0] + " " + t[1] + " " + err)
	}
	foreach (t in towns) {
		command_x(tool_change_city_size).work(player_x(0), coord3d(t[0], t[1], 0), "" + t[2])
	}
}
function resume_game() { start() }
// one row of a town per call, within the script's instruction budget
function is_scenario_completed(pl)
{
	if (town >= towns.len()) { print("STREETS_END"); return 100 }
	local t = towns[town]
	if (row == null) { print("TOWN " + t[0] + " " + t[1]); row = -%(radius)d }
	local y = t[1] + row
	local line = "ROW " + y
	for (local x = t[0] - %(radius)d; x <= t[0] + %(radius)d; x++) {
		local g = square_x(x, y).get_ground_tile()
		if (g.has_way(wt_road)) { line += " " + x + ":r" + g.get_way_dirs(wt_road); continue }
		local b = g.find_object(mo_building)
		if (b != null && b.get_city() != null) line += " " + x + (b.is_townhall() ? ":m" : ":h")
	}
	print(line)
	if (++row > %(radius)d) { town++; row = null }
	return 50
}
'''


def dist(a, b):
    q, r = a[0] - b[0], a[1] - b[1]
    return max(abs(q), abs(r), abs(q + r))


def flat_map(pak):
    out = CACHE / ("flat-%s-%d.sve" % (pak, MAP_SIZE))
    if out.exists():
        return out
    gen = CACHE / "gen"
    shutil.rmtree(gen, ignore_errors=True)
    gen.mkdir(parents=True)
    (gen / "simuconf.tab").write_text("autosave=0\n")
    saved = gen / ("autosave-%s.sve" % pak)
    proc = subprocess.Popen([str(BINARY), "-use_workdir", "-set_userdir", str(gen),
                             "-objects", pak + "/", "-lang", "en", "-flatmap", str(MAP_SIZE)],
                            cwd=ROOT / "simutrans", stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        # the hook saves and quits on its own
        proc.wait(timeout=300)
    except subprocess.TimeoutExpired:
        proc.kill()
    if not saved.exists():
        sys.exit("flat-map generation produced no save")
    shutil.copyfile(saved, out)
    return out


def grow(pak, rules, towns, timeout=900):
    """Grow towns [(q, r, citizens)] in this order,
    return [{"centre": (q, r), "tiles": {(q, r): (kind, dirs)}}] per town."""
    home = CACHE / "home"
    shutil.rmtree(home, ignore_errors=True)
    scen = home / "addons" / pak / "scenario" / "city_streets"
    scen.mkdir(parents=True)
    shutil.copyfile(flat_map(pak), scen / "map.sve")
    (home / "simuconf.tab").write_text(
        "frames_per_second=100\nfast_forward_frames_per_second=100\nautosave=0\n")
    if rules:
        shutil.copyfile(rules, home / "cityrules.tab")
    (scen / "scenario.nut").write_text(SCENARIO % dict(
        towns=", ".join("[%d,%d,%d]" % t for t in towns), radius=RADIUS))
    proc = subprocess.Popen([str(BINARY), "-use_workdir", "-set_userdir", str(home),
                             "-objects", pak + "/", "-lang", "en", "-scenario", "city_streets",
                             "-addons", "-debug", "2", "-until", "9999.1"],
                            cwd=ROOT / "simutrans", stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True)
    out, deadline, done = [], time.time() + timeout, False
    try:
        for line in proc.stdout:
            out.append(line)
            if "STREETS_END" in line:
                done = True
                break
            if "</error>" in line or "TOWN_ERROR" in line or time.time() > deadline:
                break
    finally:
        proc.kill()
    if not done:
        sys.exit("".join(out[-30:]) + "\ngame did not finish")
    towns = []
    for line in out:
        f = line.split("\t")[-1].split()
        if f[:1] == ["TOWN"]:
            towns.append({"centre": (int(f[1]), int(f[2])), "tiles": {}})
        elif f[:1] == ["ROW"]:
            for tok in f[2:]:
                x, v = tok.split(":")
                k = (int(x), int(f[1]))
                # the dump is an axial square, whose corners reach the next towns
                if dist(k, towns[-1]["centre"]) <= RADIUS:
                    towns[-1]["tiles"][k] = (v[0], int(v[1:] or 0))
    return towns


def step(k, i):
    return (k[0] + NB[i][0], k[1] + NB[i][1])


def measure(town):
    t = town["tiles"]
    roads = {k: d for k, (c, d) in t.items() if c == "r"}
    houses = {k for k, (c, d) in t.items() if c in "hm"}
    # the town's roads: those beside a building, which leaves out roads
    # running off to other towns
    own = {k: d for k, d in roads.items() if any(step(k, i) in houses for i in range(6))}
    unjoined = sum(1 for k, d in own.items() for i in range(3)
                   if step(k, i) in roads and not d & (1 << i))
    return dict(roads=len(own), houses=len(houses),
                straight=sum(1 for d in own.values() if d in (9, 18, 36)),
                dead=sum(1 for d in own.values() if bin(d).count("1") == 1),
                unjoined=unjoined,
                noroad=sum(1 for k in houses if not any(step(k, i) in roads for i in range(6))))


def report(m):
    road_share = m["roads"] / max(1, m["roads"] + m["houses"])
    per = max(1, m["roads"])
    return ("road share %.2f  straight %.2f  dead ends %.2f  unjoined %.2f  no road %d/%d"
            % (road_share, m["straight"] / per, m["dead"] / per, m["unjoined"] / per,
               m["noroad"], m["houses"]))


def draw(towns, path, r=10):
    from PIL import Image, ImageDraw
    span = 1 + max(dist(k, t["centre"]) for t in towns for k, (c, d) in t["tiles"].items() if c != "r")
    cell = int(2 * math.sqrt(3) * r * span) + 2 * r
    cols = min(2, len(towns))
    img = Image.new("RGB", (cell * cols, cell * ((len(towns) + cols - 1) // cols)), (120, 170, 90))
    d = ImageDraw.Draw(img)
    fill = {"r": (200, 200, 200), "h": (190, 120, 80), "m": (150, 40, 30)}
    for n, town in enumerate(towns):
        ox, oy = cell * (n % cols) + cell // 2, cell * (n // cols) + cell // 2

        def xy(k, c=town["centre"]):
            q, s = k[0] - c[0], k[1] - c[1]
            return ox + 1.5 * r * q, oy + math.sqrt(3) * r * (s + q / 2)

        tiles = {k: v for k, v in town["tiles"].items() if dist(k, town["centre"]) <= span}
        for k, (c, dirs) in tiles.items():
            x, y = xy(k)
            d.polygon([(x + r * math.cos(a * math.pi / 3), y + r * math.sin(a * math.pi / 3))
                       for a in range(6)], fill=fill[c], outline=(255, 255, 255))
        for k, (c, dirs) in tiles.items():
            for i in range(6):
                if c == "r" and dirs & (1 << i):
                    (x, y), (x2, y2) = xy(k), xy(step(k, i))
                    d.line([(x, y), ((x + x2) / 2, (y + y2) / 2)], fill=(40, 40, 40), width=3)
    img.save(path)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--pak", default="pak128")
    ap.add_argument("--rules")
    ap.add_argument("--pop", type=int, nargs="+", default=[1500, 3000, 6000])
    ap.add_argument("--runs", type=int, default=3)
    ap.add_argument("--png")
    a = ap.parse_args()
    if len(a.pop) > len(SPOTS):
        sys.exit("at most %d towns" % len(SPOTS))
    total = {}
    for run in range(a.runs):
        # another order and population send the random growth down another path
        order = [(s + (p + 7 * run,)) for s, p in zip(SPOTS, a.pop)]
        order = order[run % len(order):] + order[:run % len(order)]
        towns = grow(a.pak, a.rules, order)
        if run == 0 and a.png:
            draw(towns, a.png)
        for (q, r, pop), town in zip(order, towns):
            m = measure(town)
            print("run %d, +%d citizens: %s" % (run, pop, report(m)))
            for k, v in m.items():
                total[k] = total.get(k, 0) + v
    print("total: " + report(total))


if __name__ == "__main__":
    main()
