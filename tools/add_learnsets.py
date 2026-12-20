#!/usr/bin/env python3
"""Adds learnset rows for moves APPENDED to dex_moves.py, without touching any
row that is already in dex_learnsets.py.

    python3 tools/add_learnsets.py thunder-wave sleep-powder ...
    python3 tools/add_learnsets.py --offline thunder-wave ...

Why not just re-run fetch_pokeapi.py: that rebuilds EVERY species' learnset
from whatever PokeAPI says today, and a single upstream correction would quietly
change what moves existing creatures are offered or start with. This only ever
ADDS the named moves, and refuses if one is already present.

The rules are fetch_pokeapi.py's, reproduced exactly -- read it alongside:
  - methods counted: level-up and machine (TM)
  - the level gate comes from ONE version group per generation (level_vg): the
    lowest level > 0 there; if the game lacks it, the lowest level > 1 in any
    game; a level-1-only move is a starting move (1); TM-only is 0 (no gate)
Data comes from PokeAPI's own CSV dump (data/v2/csv), the same database its API
serves, because the API host is not reachable from every build machine.
"""
import csv, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
CACHE = os.path.join(HERE, "pokeapi_csv_cache")
BASE = "https://raw.githubusercontent.com/PokeAPI/pokeapi/master/data/v2/csv/"
sys.path.insert(0, HERE)
from fetch_pokeapi import level_vg, METHODS     # noqa: E402  (the rules, not a copy)
from dex_moves import MOVES                     # noqa: E402
from dex_data import DEX                        # noqa: E402

OFFLINE = "--offline" in sys.argv
SLUGS = [a for a in sys.argv[1:] if not a.startswith("--")]


def load(name):
    path = os.path.join(CACHE, name + ".csv")
    if not os.path.exists(path):
        if OFFLINE:
            sys.exit(f"missing {path} and --offline given")
        os.makedirs(CACHE, exist_ok=True)
        r = subprocess.run(["curl", "-fsS", "-m", "300", "-o", path, BASE + name + ".csv"])
        if r.returncode:
            if os.path.exists(path):
                os.remove(path)
            sys.exit(f"could not fetch {name}.csv -- refusing to work from a partial set")
    with open(path, encoding="utf-8") as f:
        return list(csv.DictReader(f))


def main():
    known = {slug for _n, slug, *_ in MOVES if slug}
    for s in SLUGS:
        if s not in known:
            sys.exit(f"{s} is not in dex_moves.py -- append it there first")
    moves = {r["identifier"]: r["id"] for r in load("moves")}
    vgs = {r["id"]: r["identifier"] for r in load("version_groups")}
    meths = {r["id"]: r["identifier"] for r in load("pokemon_move_methods")}
    want = {moves[s]: s for s in SLUGS}
    dex_count = len(DEX)

    # pokemon_id -> slug -> [(method, level, version_group)]
    details = {}
    for r in load("pokemon_moves"):
        mid = r["move_id"]
        if mid not in want:
            continue
        pid = int(r["pokemon_id"])
        if pid > dex_count:
            continue
        meth = meths.get(r["pokemon_move_method_id"])
        if meth not in METHODS:
            continue
        details.setdefault(pid, {}).setdefault(want[mid], []).append(
            (meth, int(r["level"] or 0), vgs[r["version_group_id"]]))

    path = os.path.join(HERE, "dex_learnsets.py")
    src = open(path, encoding="utf-8").read()
    added = 0
    for num in range(1, dex_count + 1):
        m = re.search(r"^    %d: \[(.*)\],$" % num, src, re.M)
        if not m:
            sys.exit(f"dex_learnsets.py has no row for {num}")
        rows = eval("[" + m.group(1) + "]")
        have = {slug for slug, _ in rows}
        new = []
        for slug, det in details.get(num, {}).items():
            if slug in have:
                sys.exit(f"{num} already learns {slug}: this script only adds")
            lvlup = [lv for meth, lv, vg in det if meth == "level-up" and vg == level_vg(num) and lv > 0]
            if not lvlup:
                lvlup = [lv for meth, lv, _vg in det if meth == "level-up" and lv > 1]
            is_tm = any(meth == "machine" for meth, _lv, _vg in det)
            has1 = any(meth == "level-up" and lv <= 1 for meth, lv, _vg in det)
            lv = min(lvlup) if lvlup else (1 if has1 else (0 if is_tm else None))
            if lv is not None:
                new.append((slug, lv))
        if not new:
            continue
        rows = sorted(rows + new, key=lambda r: (r[1], r[0]))
        line = "    %d: [%s]," % (num, ", ".join("(%r, %d)" % r for r in rows))
        src = src[:m.start()] + line + src[m.end():]
        added += len(new)
    open(path, "w", encoding="utf-8").write(src)
    print(f"added {added} learnset rows for {len(SLUGS)} moves")


if __name__ == "__main__":
    main()
