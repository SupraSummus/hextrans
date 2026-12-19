#!/usr/bin/env python3
"""Turn the raw output of tools/order_fuzz/run.sh into a report.

usage: tools/order_fuzz/run.sh | tools/order_fuzz/analyse.py > report.md
       tools/order_fuzz/analyse.py raw.txt > report.md

For every prefix P and every pair of actions X, Y that each work alone after P:

  ASYM        P X Y builds both, but in P Y X the X is refused and the two
              end states differ.  X refuses to be built where Y is, yet Y
              is accepted where X is.
  ASYM-LOST   as ASYM, but in P X Y some of what X built is gone afterwards:
              Y replaced X rather than joining it, so this may be intended.
  NONCOMMUTE  both orders build both, but the results differ.

and every case that crashed the game.

Two refusal texts come from the harness rather than the game:
"exception: Tool has no effects" is the script API turning down a tool that
says beforehand it would change nothing, which is how a player's refusal
(a signal on a junction, say) reaches a script; "(no error, but nothing
changed)" is a tool that reported success and left the region as it was.

Asymmetries matching ACCEPTED are counted in a section of their own
instead of being listed among the findings.
"""
import collections
import fileinput
import re
import sys


# Asymmetries that look intended: (refusal, refused action X, accepted action Y, why).
# The refusal is matched whole, the actions by re.search.  An educated guess,
# not a ruling: an entry goes when the game's authors say otherwise.
ACCEPTED = [
    (r"Das Feld gehoert einem anderen Spieler|This piece of land is owned by another player!", r"", r"",
     "the tile belongs to whoever built there first"),
    (r"\(no error, but nothing changed\)", r"^way ", r"^way .* by public player$",
     "the way is already there and stays with its first builder"),
    (r"\(no error, but nothing changed\)", r"^way ", r"^bridge ",
     "the way builder takes the bridge instead of building under it"),
    (r"Tile not empty\.", r"^slope ", r"^(headquarters|station|depot) ",
     "a building may stand on a slope, but blocks terraforming its tile"),
]


def accepted(err, x, y):
    for i, (e, rx, ry, _) in enumerate(ACCEPTED):
        if re.fullmatch(e, err) and re.search(rx, x) and re.search(ry, y):
            return i
    return None


def parse(lines):
    actions, res, crashes = {}, {}, []
    for line in lines:
        line = line.rstrip("\n")
        if not line.startswith("ORDERFUZZ "):
            continue
        body = line[len("ORDERFUZZ "):]
        if body.startswith("ACTION "):
            _, idx, name = body.split(" ", 2)
            actions[int(idx)] = name
        elif body.startswith("RES "):
            parts = body[4:].split("\t")
            key, ok, err = parts[0], parts[1], parts[2]
            feats = frozenset(f for f in parts[3].split(" | ") if f) if len(parts) > 3 else frozenset()
            res[key] = (ok, err.split(" || ") if err else [], feats)
        elif body.startswith("CRASH "):
            key, _, why = body[6:].partition(" :: ")
            crashes.append((key.strip(), why.strip()))
    return actions, res, crashes


def coarse(feats):
    return {f for f in feats if f.startswith("c:")}


def name(actions, i):
    i = int(i)
    return "-" if i < 0 else actions.get(i, "#%d" % i)


def key_names(actions, key):
    p, _, seq = key.partition(":")
    seq = [name(actions, a) for a in seq.split(",") if a]
    return name(actions, p), seq


def analyse(actions, res):
    asym, noncommute = [], []
    pairs = collections.defaultdict(dict)
    for key, r in res.items():
        p, _, seq = key.partition(":")
        seq = seq.split(",") if seq else []
        if len(seq) == 2:
            pairs[p][(seq[0], seq[1])] = r
    for p, d in pairs.items():
        for (x, y), xy in d.items():
            if (y, x) not in d:
                continue
            yx = d[(y, x)]
            if xy[0] == "11" and yx[0] == "10" and xy[2] != yx[2]:
                # (equal end states: X was already contained in Y)
                # X then Y works; Y then X refuses X
                single_x = res.get("%s:%s" % (p, x))
                lost = sorted(coarse(single_x[2]) - coarse(xy[2])) if single_x else []
                asym.append((p, x, y, yx[1][1] if len(yx[1]) > 1 else "", lost))
            elif xy[0] == "11" and yx[0] == "11" and x < y and xy[2] != yx[2]:
                noncommute.append((p, x, y, sorted(xy[2] - yx[2]), sorted(yx[2] - xy[2])))
    return asym, noncommute


def main():
    actions, res, crashes = parse(fileinput.input())
    asym, noncommute = analyse(actions, res)
    out = sys.stdout.write

    hits = collections.Counter()
    found = []
    for a in asym:
        i = accepted(a[3], name(actions, a[1]), name(actions, a[2]))
        if i is None:
            found.append(a)
        else:
            hits[i] += 1

    out("# Order fuzzer report\n\n")
    out("%d actions, %d runs, %d crashes, %d asymmetric pairs (%d accepted), %d non-commuting pairs.\n\n"
        % (len(actions), len(res), len(crashes), len(asym), len(asym) - len(found), len(noncommute)))

    out("## Crashes\n\n")
    for key, why in crashes:
        p, seq = key_names(actions, key)
        out("- prefix [%s], then %s: `%s`\n" % (p, " -> ".join("[%s]" % s for s in seq), why))
    out("\n")

    def section(title, rows):
        out("## %s\n\n" % title)
        # group by the refusal message, then by the pair of actions
        by_err = collections.defaultdict(list)
        for p, x, y, err, lost in rows:
            by_err[err].append((p, x, y, lost))
        for err, items in sorted(by_err.items(), key=lambda kv: -len(kv[1])):
            out("### Refused with: `%s` (%d)\n\n" % (err or "(no message)", len(items)))
            for p, x, y, lost in sorted(items, key=lambda t: (int(t[0]), int(t[1]), int(t[2]))):
                out("- prefix [%s]: [%s] then [%s] works; [%s] then [%s] refuses the latter"
                    % (name(actions, p), name(actions, x), name(actions, y), name(actions, y), name(actions, x)))
                if lost:
                    out("; lost in the working order: %s" % "; ".join(lost))
                out("\n")
            out("\n")

    section("ASYM: refused one way, accepted the other", [a for a in found if not a[4]])
    section("ASYM-LOST: the working order replaced the first action", [a for a in found if a[4]])

    out("## ACCEPTED: asymmetries that look intended\n\n")
    for i, (_, _, _, why) in enumerate(ACCEPTED):
        out("- %d: %s\n" % (hits[i], why))
    out("\n")

    out("## NONCOMMUTE: both orders work, results differ\n\n")
    for p, x, y, only_xy, only_yx in sorted(noncommute, key=lambda t: (int(t[0]), int(t[1]), int(t[2]))):
        out("- prefix [%s]: [%s] / [%s]\n" % (name(actions, p), name(actions, x), name(actions, y)))
        out("  - only first-then-second: %s\n" % ("; ".join(only_xy) or "-"))
        out("  - only second-then-first: %s\n" % ("; ".join(only_yx) or "-"))


if __name__ == "__main__":
    main()
