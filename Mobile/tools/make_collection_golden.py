#!/usr/bin/env python3
"""Makes tests/fixtures/collection_golden.json.qz (JSON, packed the way qCompress() of Qt does: the length, then zlib): what collection.py
answers - the species of a name, the forms a species evolves into, the CP cap and the PvPoke format of a league, the species and level of a
scanned Pokémon (identify), the cost of powering up, the best level under a cap and how well the IVs fit it, what each Pokémon is worth in
each league (evaluate), the teams of three with the simulator (build_teams), the wanted list, the Pokémon that are protected, the team file of
the battle (battle_team_entries), the name of a league's tag, and an appraisal bar: the file that the C++ port,
SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonGoCollection.cpp, is tested against.

    python3 tools/make_collection_golden.py --data DIR   writes the file from PvPoke's files in DIR (downloaded with the names that
                                                          collection.fetch() gives them: gamemaster_pokemon.json, gamemaster_formats.json,
                                                          rankings_<cup>_overall_rankings-<cap>.json)
    python3 tools/make_collection_golden.py --check      says whether the file is what the code does now (the data in the file is used:
                                                          no download)

The file holds its own data: a part of PvPoke's species (the top of each league and their families, a few hundred), the formats and the
top of the rankings of three leagues; then the questions and what collection.py answered.  The simulator of the teams (battle_engine.py,
models/battle_data.json) is the one of the bot."""
import argparse
import json
import os
import random
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, ROOT)
import battle_engine as BE  # noqa: E402
import collection as C  # noqa: E402

OUT = os.path.join(ROOT, "tests", "fixtures", "collection_golden.json.qz")
SEED = 20261206
LEAGUES = [{"title": "Great League: Mega Edition", "cap": 1500, "cup": "mega"},
           {"title": "Ultra League", "cap": 2500, "cup": "all"},
           {"title": "Master League", "cap": 10000, "cup": "all"}]
TOP = 90                    # the top this many of each league are in the file (with their families)
EXTRA = 160                 # and this many other species (so that a nickname can fit more than one)
MONS = 70


# ---------------------------------------------------------------------- the data

def pick_data(folder):
    """(table rows, formats, {title: ranking rows}) from the downloaded files: a part that is small enough for the file."""
    def load(name):
        with open(os.path.join(folder, name), encoding="utf-8") as f:
            return json.load(f)
    rows = load("gamemaster_pokemon.json")
    formats = load("gamemaster_formats.json")
    by_id = {r["speciesId"]: r for r in rows}
    want, ranks = set(), {}
    for lg in LEAGUES:
        rk = load("rankings_%s_overall_rankings-%d.json" % (lg["cup"], lg["cap"]))[:TOP]
        ranks[lg["title"]] = [{"speciesId": r["speciesId"], "score": r.get("score", 0), "moveset": r.get("moveset") or [],
                               "scores": (r.get("scores") or [0] * 6)[:3]} for r in rk]
        want.update(r["speciesId"].replace("_shadow", "") for r in rk)
    rnd = random.Random(SEED)
    others = sorted(r["speciesId"] for r in rows if r.get("released", True) and r["speciesId"] not in want)
    want.update(rnd.sample(others, EXTRA))
    for base in ("eevee", "vaporeon", "jolteon", "flareon", "pikachu", "stunfisk_galarian", "zamazenta_hero", "zamazenta_crowned_shield",
                 "mr_mime", "mr_mime_galarian", "farfetchd", "medicham", "azumarill", "marill", "azurill", "gastly", "haunter",
                 "gengar", "dratini", "dragonair", "dragonite", "bulbasaur", "ivysaur", "venusaur", "venusaur_shadow", "lickitung"):
        if base in by_id:
            want.add(base)
    changed = True
    while changed:                                   # the families: what each one evolves into
        changed = False
        for sid in list(want):
            for e in ((by_id.get(sid) or {}).get("family") or {}).get("evolutions") or []:
                if e in by_id and e not in want:
                    want.add(e)
                    changed = True
    keep = ("dex", "speciesName", "speciesId", "baseStats", "types", "fastMoves", "chargedMoves", "eliteMoves", "legacyMoves", "tags",
            "released", "family")
    table = [{k: r[k] for k in keep if k in r} for r in rows if r["speciesId"] in want]
    return table, formats, ranks


def ranks_of(raw):
    """What collection.rankings() makes of the ranking rows."""
    return {title: {r["speciesId"]: {"score": float(r.get("score", 0)), "moveset": r.get("moveset") or [],
                                     "roles": (r.get("scores") or [0] * 6)[:3], "rank": i + 1}
                    for i, r in enumerate(rows)}
            for title, rows in raw.items()}


# ---------------------------------------------------------------------- the questions

CONFUSED = {"o": "0", "i": "l", "l": "i", "e": "c", "a": "o", "u": "v", "n": "m"}


def misread(name, rnd):
    if len(name) < 4:
        return name
    i = rnd.randrange(1, len(name) - 1)
    kind = rnd.randrange(3)
    if kind == 0:
        return name[:i] + name[i + 1:]
    if kind == 1:
        return name[:i] + CONFUSED.get(name[i], name[i]) + name[i + 1:]
    return name[:i] + name[i] + name[i:]


def plain_ids(table):
    return [sid for sid, row in table.items()
            if not any(t in ("mega", "shadow") for t in row["tags"]) and not sid.endswith(("_shadow", "_mega", "_mega_x", "_mega_y"))]


def make_mons(table, rnd):
    """A collection: Pokémon with IVs, a level and the CP and HP of that level, some shadow, lucky or purified, some with candy and moves."""
    ids = plain_ids(table)
    mons = []
    for i in range(MONS):
        sid = rnd.choice(ids)
        ivs = [rnd.randrange(16) for _ in range(3)] if rnd.random() < 0.7 else [rnd.choice((0, 1, 2)), rnd.randrange(12, 16), rnd.randrange(12, 16)]
        lv = rnd.randrange(2, 81) / 2
        base = table[sid]["base"]
        cp, hp = C.cp_of(base, ivs, lv), C.hp_of(base, ivs, lv)
        m = {"id": "%s-%d-%d-%d-%d" % (sid, cp, ivs[0], ivs[1], ivs[2]), "name": table[sid]["name"], "species": sid, "cp": cp,
             "ivs": ivs, "level": lv if rnd.random() < 0.8 else None, "hp": hp}
        r = rnd.random()
        if r < 0.15:
            m["shadow"] = True
        elif r < 0.22:
            m["lucky"] = True
        elif r < 0.27:
            m["purified"] = True
        if rnd.random() < 0.3:
            m["candy"] = rnd.randrange(0, 400)
            m["xl"] = rnd.randrange(0, 60)
        if rnd.random() < 0.25:
            row = table[sid]
            fast = rnd.choice(row["fast"]) if row["fast"] else None
            ch = rnd.sample(row["charged"], min(len(row["charged"]), rnd.choice((1, 2)))) if row["charged"] else []
            m["moves"] = {"fast": fast, "charged": ch}
        mons.append(m)
    mons.append(dict(mons[0], id=mons[0]["id"] + "#2"))       # (two that are the same)
    return mons


def jsonable(x):
    if isinstance(x, tuple):
        return [jsonable(v) for v in x]
    if isinstance(x, list):
        return [jsonable(v) for v in x]
    if isinstance(x, set):
        return sorted(jsonable(v) for v in x)
    if isinstance(x, dict):
        return {str(k): jsonable(v) for k, v in x.items()}
    return x


def answers(data):
    """The questions and what collection.py answers, from the data in the file."""
    table = C.species_table(data["table"])
    ranks = ranks_of(data["ranks"])
    formats = data["formats"]
    rnd = random.Random(SEED + 1)
    ids = plain_ids(table)
    out = {}

    names = ["Galarian Stunfisk", "Zamazenta", "Mr. Mime", "Galarian Mr. Mime", "Farfetch'd", "Eevee", "Eeve", "Pikachu", "", "Xyzzy",
             "Venusaur", "Dragonlte", "Medicham", "Azumarill", "Gengar", "Lickitung", "Ninetales", "Alolan Ninetales"]
    names += [table[rnd.choice(ids)]["name"] for _ in range(40)]
    names += [misread(table[rnd.choice(ids)]["name"], rnd) for _ in range(60)]
    out["find_species"] = [[n, C.find_species(n, table)] for n in names]
    out["family_forms"] = [[sid, C.family_forms(sid, table)] for sid in ids[:: max(1, len(ids) // 80)] + ["nonexistent"]]
    caps = ["Max CP per Pokémon: 2.500", "Max CP per Pokémon: 1,500", "No limit", "Unlimited", "MAX CP 500", "1500", "nothing", "CP 2 500",
            "Max CP per Pokémon: 10.000", ""]
    out["parse_cap"] = [[t, C.parse_cap(t)] for t in caps]
    titles = [("GREAT LEAGUE", 1500), ("Great League: Mega Edition", 1500), ("Ultra League", 2500), ("Master League", 10000),
              ("2026 Fable Cup: Great League Edition", 1500), ("Catch Cup", 1500), ("Little Cup", 500), ("Master League: Mega Edition", 10000),
              ("Spectral Cup", 1500), ("Unknown Cup", 1500), ("Premier Cup: Master League", 10000), ("Cauldron Cup", 2500)]
    out["match_format"] = [[t, cap, list(C.match_format(t, cap, formats))] for t, cap in titles]

    cases = []
    for _ in range(90):
        sid = rnd.choice(ids)
        base = table[sid]["base"]
        ivs = [rnd.randrange(16) for _ in range(3)]
        lv = rnd.randrange(2, 101) / 2
        cp, hp = C.cp_of(base, ivs, lv), C.hp_of(base, ivs, lv)
        kind = rnd.randrange(6)
        name = table[sid]["name"]
        types = None
        if kind == 1:
            name = misread(name, rnd)
        elif kind == 2:
            name = rnd.choice(("Bob", "Mijn Held", "PVP 1", "X"))
        elif kind == 3:
            name = None
            types = table[sid]["types"]
        elif kind == 4:
            hp = hp + rnd.choice((-1, 1))
        elif kind == 5:
            cp = cp + rnd.choice((-3, 2))
        cases.append([cp, ivs, hp if rnd.random() < 0.85 else None, types, name])
    out["identify"] = [[c, list(C.identify(c[0], c[1], c[2], c[3], c[4], table))] for c in cases]
    out["level_from_cp"] = [[c[0], c[1], sid, C.level_from_cp(table[sid]["base"], c[1], c[0], exact=False)]
                            for c, sid in zip(cases[:30], ids[:30])]

    pc = []
    for _ in range(40):
        a = rnd.randrange(2, 99) / 2
        b = rnd.randrange(2, 101) / 2
        flags = [rnd.random() < 0.3, rnd.random() < 0.3, rnd.random() < 0.2]
        pc.append([a, b, flags, list(C.power_cost(a, b, *flags))])
    out["power_cost"] = pc

    bu = []
    for _ in range(60):
        sid = rnd.choice(ids)
        ivs = [rnd.randrange(16) for _ in range(3)]
        cap = rnd.choice((500, 1500, 2500, 10000))
        lo = rnd.choice((1.0, 1.0, rnd.randrange(2, 81) / 2))
        b = C.best_under(table[sid]["base"], ivs, cap, lo)
        bu.append([sid, ivs, cap, lo, list(b) if b else None, C.iv_fit(table[sid]["base"], ivs, cap)])
    out["best_under"] = bu

    mons = make_mons(table, rnd)
    out["mons"] = mons
    evals = C.evaluate(mons, LEAGUES, table, ranks)
    out["evaluate"] = evals
    out["moves_status"] = [[m["id"], form, C.moves_status(m, form, ranks[LEAGUES[0]["title"]].get(form, {}).get("moveset"), table)]
                           for m in mons[:40] for form in C.family_forms(m["species"], table)[:2]]
    plain_teams = C.build_teams(mons, evals, LEAGUES, table, None)
    out["teams_plain"] = plain_teams
    teams = C.build_teams(mons, evals, LEAGUES, table, ranks)
    out["teams"] = teams
    out["wanted"] = C.wanted_list(mons, evals, LEAGUES, ranks)
    out["protected"] = sorted(C.protected_ids(mons, evals, teams))
    out["best_league"] = {mid: max(e, key=lambda t: e[t]["value"]) for mid, e in evals.items()}
    out["battle_team"] = [[lg, C.battle_team_entries(teams, lg)]
                          for lg in ("Great League", "great", "Ultra League", "Master", "Little Cup", "", "League")]
    out["tag_name"] = [[t, n, C.tag_name(t, n)] for t in ("Great League: Mega Edition", "2026 GO LAIC Cup: Great League Edition",
                                                       "Ultra League", "Master League: Mega Edition", "  Great   League  ")
                       for n in (12, 24, 30, 60)]
    out["bar_value"] = [[f, t, C.bar_value(f, t)] for f, t in ((0, 300), (300, 300), (150, 300), (99, 300), (101, 300), (10, 0), (51, 307))]
    return jsonable(out)


# ---------------------------------------------------------------------- the file

def text(data):
    doc = {"leagues": LEAGUES, "table": data[0], "formats": data[1], "ranks": data[2]}
    doc["answers"] = answers(doc)
    return json.dumps(doc, sort_keys=True, separators=(",", ":"), allow_nan=False, ensure_ascii=False)


def pack(data):
    raw = data.encode()
    return struct.pack(">I", len(raw)) + zlib.compress(raw, 9)


def unpack(blob):
    return zlib.decompress(blob[4:]).decode()


def check():
    stored = json.loads(unpack(open(OUT, "rb").read()))
    now = json.loads(text((stored["table"], stored["formats"], stored["ranks"])))
    if now != stored:
        bad = [k for k in now["answers"] if now["answers"].get(k) != stored["answers"].get(k)]
        print("the file is not what collection.py answers now: %s" % ", ".join(bad))
        return 1
    return 0


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--data", help="the folder with PvPoke's downloaded files")
    args = parser.parse_args()
    if args.check:
        sys.exit(check())
    if args.data:
        data = pick_data(args.data)
    else:
        stored = json.loads(unpack(open(OUT, "rb").read()))
        data = (stored["table"], stored["formats"], stored["ranks"])
    doc = text(data)
    with open(OUT, "wb") as f:
        f.write(pack(doc))
    print("wrote %s: %d species, %d bytes" % (OUT, len(data[0]), len(doc)))


if __name__ == "__main__":
    BE.load()
    main()
