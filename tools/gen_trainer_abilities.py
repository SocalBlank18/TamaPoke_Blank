#!/usr/bin/env python3
"""Generates trainer_abilities.h/.cpp: the ability each gym leader, Elite 4
member and champion's Pokemon has IN THE GAME ITS LADDER COMES FROM.

    python3 tools/gen_trainer_abilities.py            # fetches into tools/trainer_abilities_cache/
    python3 tools/gen_trainer_abilities.py --offline
    then: python3 tools/gen_abilities.py --offline    # picks up any new ability names

How the games decide it -- checked in the disassemblies, not assumed:

  FireRed / Emerald  (pokefirered, pokeemerald: src/battle_main.c,
                      CreateNPCTrainerParty). personality = 0x78, 0x80 or 0x88
                      + (a name hash << 8): always EVEN. CreateBoxMon takes the
                      ability slot from `personality & 1`, so it is always 0.
  Platinum           (pokeplatinum: src/trainer_data.c, TrainerData_BuildParty).
                      PID = (rnd << 8) + 120 or 136: always EVEN, and
                      src/pokemon.c picks ABILITY_2 only `if (monPersonality & 1)`.

So in all three a trainer's Pokemon has its species' FIRST ability -- as that
GAME defines it, which is not always today's (Gengar was LEVITATE until Gen 7).
Each ladder therefore reads its own game's species table:

  KANTO   FireRed       pokefirered src/data/pokemon/species_info.h
  HOENN   Emerald       pokeemerald src/data/pokemon/species_info.h
  SINNOH  Platinum      pokeplatinum res/pokemon/<species>/data.json
  JOHTO   Crystal has NO abilities (Gen 2). Its remake, HeartGold/SoulSilver,
          is Gen 4 with the same trainer formula, so Platinum's Gen 4 table is
          used. The TEAMS stay Crystal's.
  UNOVA, KALOS, ALOLA  no disassembly exists. First regular ability from modern
          data (PokeAPI), printed as NOT VERIFIED -- exactly like their rosters.

A species the game had not invented yet (a Gen 4 evolution on a Gen 3 ladder,
or a deliberate substitution) also falls back to modern data, and is listed.
"""
import csv, os, re, subprocess, sys, json

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CACHE = os.path.join(HERE, "trainer_abilities_cache")
sys.path.insert(0, HERE)
from dex_data import DEX              # noqa: E402
import verify_rosters as vr           # noqa: E402  (the ONE trainers.h parser)

FR = "https://raw.githubusercontent.com/pret/pokefirered/master/src/data/pokemon/species_info.h"
EM = "https://raw.githubusercontent.com/pret/pokeemerald/master/src/data/pokemon/species_info.h"
PT = "https://raw.githubusercontent.com/pret/pokeplatinum/main/res/pokemon/%s/data.json"
SOURCE = {"KANTO": "frlg", "HOENN": "emerald", "SINNOH": "platinum", "JOHTO": "platinum"}
VERIFIED = {"KANTO", "HOENN", "SINNOH", "JOHTO"}
OFFLINE = "--offline" in sys.argv


def norm(s):
    return re.sub(r"[^A-Z0-9]", "", s.upper())


# our dex names, keyed the way the games spell them
OUR = {}
for row in DEX:
    OUR[row[0]] = norm(row[2])
OUR[29], OUR[32] = "NIDORANF", "NIDORANM"     # ours read NIDORAN H / NIDORAN M


def get(url, path):
    if not os.path.exists(path):
        if OFFLINE:
            sys.exit(f"missing {path} and --offline given")
        r = subprocess.run(["curl", "-fsS", "-m", "60", "-o", path, url])
        if r.returncode:
            if os.path.exists(path):
                os.remove(path)
            return None
    return open(path, encoding="utf-8").read()


def ident(ability_const):           # ABILITY_LIGHTNING_ROD or LIGHTNING_ROD -> lightning-rod
    if ability_const.startswith("ABILITY_"):
        ability_const = ability_const[len("ABILITY_"):]
    return ability_const.lower().replace("_", "-")


def gen3_table(url, name):
    text = get(url, os.path.join(CACHE, name))
    if text is None:
        sys.exit(f"could not fetch {url} -- refusing to generate from a partial set")
    out = {}
    for m in re.finditer(r"\[SPECIES_(\w+)\]\s*=\s*\{(.*?)\.abilities\s*=\s*\{ABILITY_(\w+),\s*ABILITY_(\w+)\}",
                         text, re.S):
        out[norm(m.group(1))] = ident(m.group(3))
    if len(out) < 380:
        sys.exit(f"{name}: only {len(out)} species parsed -- the format changed?")
    return out


def platinum_first(dex):
    folder = DEX[dex - 1][2].lower()
    folder = {29: "nidoran_f", 32: "nidoran_m", 83: "farfetchd", 122: "mr_mime",
              250: "ho_oh", 439: "mime_jr", 474: "porygon_z"}.get(dex, re.sub(r"[^a-z0-9]+", "_", folder).strip("_"))
    text = get(PT % folder, os.path.join(CACHE, f"pt_{folder}.json"))
    if text is None:
        return None
    first = json.loads(text)["abilities"][0]
    return None if first == "ABILITY_NONE" else ident(first)


def modern_first():
    path = os.path.join(HERE, "abilities_cache", "pokemon_abilities.csv")
    names = os.path.join(HERE, "abilities_cache", "abilities.csv")
    if not (os.path.exists(path) and os.path.exists(names)):
        sys.exit("run tools/gen_abilities.py first: it fetches tools/abilities_cache/")
    ab = {r["id"]: r["identifier"] for r in csv.DictReader(open(names))}
    out = {}
    for r in csv.DictReader(open(path)):
        if r["is_hidden"] == "0" and r["slot"] == "1":
            out[int(r["pokemon_id"])] = ab[r["ability_id"]]
    return out


def main():
    os.makedirs(CACHE, exist_ok=True)
    tables = {"frlg": gen3_table(FR, "frlg_species_info.h"),
              "emerald": gen3_table(EM, "emerald_species_info.h")}
    modern = modern_first()
    regions = vr.all_regions()
    rows, needed, fallbacks = [], set(), []
    for region in regions:
        src = SOURCE.get(region)
        trainers = vr.ours(region)
        reg_rows = []
        for tname, team in trainers:
            slots = []
            for dex, _lvl in team:
                ab = None
                if src in ("frlg", "emerald"):
                    ab = tables[src].get(OUR[dex])
                elif src == "platinum":
                    ab = platinum_first(dex)
                how = src if ab else "modern"
                if not ab:
                    ab = modern[dex]
                    if src:
                        fallbacks.append(f"{region} {tname}: {DEX[dex-1][2]} not in {src}")
                needed.add(ab)
                slots.append((dex, ab))
            reg_rows.append((tname, slots))
        rows.append((region, reg_rows))

    with open(os.path.join(HERE, "trainer_abilities.txt"), "w") as f:
        f.write("# GENERATED by gen_trainer_abilities.py: ability names the ladders use.\n")
        f.write("# gen_abilities.py adds any of these the species table does not.\n")
        for a in sorted(needed):
            f.write(a + "\n")

    team_max = max(len(s) for _, rr in rows for _, s in rr)
    count = max(len(rr) for _, rr in rows)
    h = ["// GENERATED by tools/gen_trainer_abilities.py. Do not edit.",
         "#pragma once", "#include <stdint.h>", "",
         f"#define TA_REGIONS {len(rows)}", f"#define TA_TRAINERS {count}", f"#define TA_TEAM {team_max}", "",
         "// The dex rides along so a stale table is caught: trainerAbility() only",
         "// trusts an entry whose dex matches the roster, and ability_test fails if any",
         "// does not.",
         "struct TrainerAbility { uint16_t dex; uint8_t ability; };",
         "extern const TrainerAbility TRAINER_ABILITIES[TA_REGIONS][TA_TRAINERS][TA_TEAM];",
         "extern const bool TRAINER_ABILITIES_VERIFIED[TA_REGIONS];", ""]
    c = ["// GENERATED by tools/gen_trainer_abilities.py. Do not edit.",
         '#include "trainer_abilities.h"', '#include "ability_data.h"', "",
         "const TrainerAbility TRAINER_ABILITIES[TA_REGIONS][TA_TRAINERS][TA_TEAM] = {"]
    for region, rr in rows:
        c.append(f"  {{ // {region} ({SOURCE.get(region, 'modern data, NOT VERIFIED')})")
        for tname, slots in rr:
            cells = ", ".join(f"{{{d}, AB_{a.upper().replace('-', '_')}}}" for d, a in slots)
            c.append(f"    {{ {cells} }},  // {tname}")
        c.append("  },")
    c.append("};")
    c.append("const bool TRAINER_ABILITIES_VERIFIED[TA_REGIONS] = { " +
             ", ".join("true" if r in VERIFIED else "false" for r, _ in rows) + " };")
    open(os.path.join(ROOT, "trainer_abilities.h"), "w").write("\n".join(h) + "\n")
    open(os.path.join(ROOT, "trainer_abilities.cpp"), "w").write("\n".join(c) + "\n")

    n = sum(len(s) for _, rr in rows for _, s in rr)
    print(f"{n} trainer Pokemon across {len(rows)} ladders, {len(needed)} distinct abilities")
    for region, _ in rows:
        print(f"  {region:7} {SOURCE.get(region, 'modern data -- NOT VERIFIED (no disassembly)')}")
    if fallbacks:
        print(f"{len(fallbacks)} species the source game did not have yet, modern data used:")
        for f_ in fallbacks:
            print("   ", f_)


if __name__ == "__main__":
    main()
