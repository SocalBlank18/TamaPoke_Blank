#!/usr/bin/env python3
"""Generates ability_data.h / ability_data.cpp from PokeAPI's own CSV tables.

    python3 tools/gen_abilities.py            # fetches into tools/abilities_cache/
    python3 tools/gen_abilities.py --offline  # uses the cache only

Which ability a SPECIES has comes from the data. Which abilities DO something
is decided here, in IMPLEMENTED, and must match battle.cpp -- ability_test fails
if an implemented ability has no effect wired up, or the reverse.

Per species we keep up to two abilities, in this order:
  1. its regular abilities that battle.cpp implements (a creature with two
     gets one of them, rolled at random and stored -- see ability.h)
  2. failing that, its hidden ability, if battle.cpp implements it
  3. failing that, its first regular ability anyway. It is shown, honestly
     marked as having no effect here (weather and field abilities: there is
     no weather in TamaPoke).

Names are the official ones for ES, FR, DE and IT, uppercased and with accents
removed (the panel font is ASCII-only; German umlauts become AE/OE/UE, as the
natures already do). There is no official Portuguese, so PT uses English -- the
same thing the species and type names do in every language.
"""
import csv, io, os, subprocess, sys, unicodedata

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CACHE = os.path.join(HERE, "abilities_cache")
BASE = "https://raw.githubusercontent.com/PokeAPI/pokeapi/master/data/v2/csv/"
FILES = ["abilities", "pokemon_abilities", "ability_names"]

sys.path.insert(0, HERE)
from dex_data import DEX  # noqa: E402  (the committed dex, so the count can never drift)
DEX_COUNT = len(DEX)

# Order matters only for display grouping; the enum is generated from it.
IMPLEMENTED = """
overgrow blaze torrent swarm huge-power pure-power guts hustle technician
adaptability sheer-force reckless tinted-lens sniper super-luck iron-fist
strong-jaw normalize scrappy unaware mold-breaker
levitate flash-fire water-absorb volt-absorb dry-skin lightning-rod storm-drain
sap-sipper motor-drive wonder-guard thick-fat heatproof sturdy multiscale filter
solid-rock prism-armor marvel-scale fur-coat battle-armor shell-armor
magic-guard rock-head
static flame-body poison-point effect-spore rough-skin iron-barbs poison-touch
aftermath synchronize
limber insomnia vital-spirit sweet-veil immunity water-veil magma-armor own-tempo
shield-dust serene-grace
intimidate download clear-body white-smoke full-metal-body hyper-cutter
big-pecks inner-focus oblivious competitive defiant contrary
moxie beast-boost justified rattled weak-armor anger-point
compound-eyes no-guard tangled-feet hustle skill-link
shed-skin speed-boost poison-heal early-bird truant
quick-feet stall prankster
""".split()
IMPLEMENTED = list(dict.fromkeys(IMPLEMENTED))   # keep order, drop repeats

LANGS = [("es", 7), ("en", 9), ("fr", 5), ("de", 6), ("it", 8), ("pt", 9)]


def fetch(offline):
    os.makedirs(CACHE, exist_ok=True)
    for f in FILES:
        path = os.path.join(CACHE, f + ".csv")
        if os.path.exists(path):
            continue
        if offline:
            sys.exit(f"missing {path} and --offline given")
        r = subprocess.run(["curl", "-fsS", "-m", "120", "-o", path, BASE + f + ".csv"])
        if r.returncode:
            sys.exit(f"could not fetch {f}.csv -- refusing to generate from a partial set")


def rows(name):
    with open(os.path.join(CACHE, name + ".csv"), encoding="utf-8") as fh:
        return list(csv.DictReader(fh))


def ascii_upper(s):
    for a, b in (("ä", "ae"), ("ö", "oe"), ("ü", "ue"), ("Ä", "AE"), ("Ö", "OE"),
                 ("Ü", "UE"), ("ß", "ss"), ("’", "'"), ("œ", "oe"), ("Œ", "OE")):
        s = s.replace(a, b)
    s = unicodedata.normalize("NFKD", s)
    s = "".join(c for c in s if not unicodedata.combining(c))
    s = s.upper()
    bad = [c for c in s if not (32 <= ord(c) < 127)]
    if bad:
        sys.exit(f"non-ASCII left in ability name {s!r}: {bad}")
    return s


def cname(ident):
    return "AB_" + ident.upper().replace("-", "_")


def main():
    fetch("--offline" in sys.argv)
    ab = {int(r["id"]): r["identifier"] for r in rows("abilities")}
    by_ident = {v: k for k, v in ab.items()}
    for i in IMPLEMENTED:
        if i not in by_ident:
            sys.exit(f"IMPLEMENTED names an ability PokeAPI does not have: {i}")
    impl = set(IMPLEMENTED)

    reg, hid = {}, {}
    for r in rows("pokemon_abilities"):
        p = int(r["pokemon_id"])
        if p > DEX_COUNT:
            continue
        (hid if r["is_hidden"] == "1" else reg).setdefault(p, []).append(
            (int(r["slot"]), ab[int(r["ability_id"])]))
    chosen = {}
    for p in range(1, DEX_COUNT + 1):
        r = [a for _, a in sorted(reg.get(p, []))]
        h = [a for _, a in sorted(hid.get(p, []))]
        if not r:
            sys.exit(f"species {p} has no regular ability in the data")
        c = [a for a in r if a in impl][:2]
        if not c:
            c = [a for a in h if a in impl][:1]
        if not c:
            c = r[:1]
        chosen[p] = c

    # enum: implemented first, then the display-only ones that species use --
    # and the ones gym leaders' Pokemon have in their own games
    # (tools/gen_trainer_abilities.py), which can be an older ability a species
    # has since lost (Gengar's LEVITATE).
    trainer = set()
    tpath = os.path.join(HERE, "trainer_abilities.txt")
    if os.path.exists(tpath):
        for line in open(tpath):
            line = line.strip()
            if line and not line.startswith("#"):
                if line not in by_ident:
                    sys.exit(f"trainer_abilities.txt names an unknown ability: {line}")
                trainer.add(line)
    shown_only = sorted(({a for c in chosen.values() for a in c} | trainer) - impl)
    order = IMPLEMENTED + shown_only
    idx = {a: i + 1 for i, a in enumerate(order)}

    names = {}
    for r in rows("ability_names"):
        names.setdefault(int(r["ability_id"]), {})[int(r["local_language_id"])] = r["name"]
    table = []
    for code, lid in LANGS:
        row = []
        for a in order:
            nm = names.get(by_ident[a], {}).get(lid) or names[by_ident[a]][9]
            row.append(ascii_upper(nm))
        table.append(row)
    longest = max(len(n) for row in table for n in row)

    h = io.StringIO()
    h.write("// GENERATED by tools/gen_abilities.py from PokeAPI's CSVs. Do not edit.\n")
    h.write("#pragma once\n#include <stdint.h>\n\n")
    h.write(f"#define ABILITY_COUNT {len(order) + 1}   // including AB_NONE\n")
    h.write(f"#define AB_IMPL_COUNT {len(IMPLEMENTED) + 1}   // ids below this DO something\n")
    h.write(f"#define ABILITY_NAME_MAX {longest}\n\n")
    h.write("enum AbilityId : uint8_t {\n  AB_NONE = 0,\n")
    for a in order:
        h.write(f"  {cname(a)} = {idx[a]},{'' if a in impl else '   // shown only'}\n")
    h.write("};\n\n")
    h.write("// [language][ability], languages in i18n.h order (ES EN FR DE IT PT)\n")
    h.write(f"extern const char *const ABILITY_NAMES[6][ABILITY_COUNT];\n")
    h.write("// up to two per species; [1] is AB_NONE when there is only one\n")
    h.write(f"extern const uint8_t SPECIES_ABILITY[{DEX_COUNT + 1}][2];\n")

    c = io.StringIO()
    c.write("// GENERATED by tools/gen_abilities.py from PokeAPI's CSVs. Do not edit.\n")
    c.write('#include "ability_data.h"\n\n')
    c.write("const char *const ABILITY_NAMES[6][ABILITY_COUNT] = {\n")
    for (code, _), row in zip(LANGS, table):
        c.write(f"  {{ \"-\",  // {code}\n")
        for i in range(0, len(row), 6):
            c.write("    " + " ".join(f'"{n}",' for n in row[i:i + 6]) + "\n")
        c.write("  },\n")
    c.write("};\n\n")
    c.write(f"const uint8_t SPECIES_ABILITY[{DEX_COUNT + 1}][2] = {{\n  {{ 0, 0 }},\n")
    for p in range(1, DEX_COUNT + 1):
        a = chosen[p] + [None]
        second = cname(a[1]) if a[1] else "AB_NONE"
        c.write(f"  {{ {cname(a[0])}, {second} }},  // {p} {DEX[p - 1][2]}\n")
    c.write("};\n")

    open(os.path.join(ROOT, "ability_data.h"), "w").write(h.getvalue())
    open(os.path.join(ROOT, "ability_data.cpp"), "w").write(c.getvalue())
    n_impl = sum(1 for p in chosen if chosen[p][0] in impl)
    print(f"{len(IMPLEMENTED)} implemented, {len(shown_only)} shown only; "
          f"{n_impl}/{DEX_COUNT} species have a working ability; longest name {longest}")


if __name__ == "__main__":
    main()
