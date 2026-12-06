#!/usr/bin/env python3
"""Makes tests/fixtures/teams_golden.json.qz (JSON, packed the way qCompress() of Qt does: the length, then zlib): what gamebot.py does on the phone for
"Your Pokémon and teams" - the way to the Pokémon storage and its tabs (_open_storage()), the readers of a Pokémon's page and appraisal (_bars(),
_read_cp(), _read_name(), _read_hp(), _read_page(), _green_button()), the scan of the storage (scan_collection(): the appraisal opened, one Pokémon
after the other, the end of the list, a closed appraisal opened again, a search, the flags), the tags of the leagues (make_league_tags()), the tags of
the team members (tag_team_members()) and their moves and candy (check_team()): the file that the C++ port,
SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonGoTeams.cpp, is tested against.

    python3 tools/make_teams_golden.py            writes the file
    python3 tools/make_teams_golden.py --check    says whether the file is what the code does now (the stories stored in it are played again)

The stories are played on a pretend phone ('sim') with the map, the main menu, the storage (tabs POKEMON and TAGS, a search), the page of a Pokémon,
its menu, the professor who talks before the appraisal, the appraisal with its three bars, the form CREATE TAG, the list of tags of a Pokémon and the
lower part of a page with the moves: a touch, a swipe or a typed text changes the screen the way the game does.  The pictures are drawn with the ops of
tools/make_throw_golden.py (the bars and the green button are read from them for real); what the text readers read is told by the frame (the lines of
the page, and the one line that tesseract reads in a part of the picture: its size and mean are kept, with the characters it was told to read).  The
species of PvPoke are a few rows of the file (the CP and HP of each Pokémon are worked out with them).  The collection of the game is held by the story
too: what it was at the start, and every time it is kept.  What the code is GIVEN: screenshots, the lines and the one-line readings, the answers of
adb, the collection and the teams.  What it DOES: tap, back, swipe, sleep, log, save (a picture that is kept), adb, save_collection, make_teams, then at
the end of every call: result and state (the collection)."""
import argparse
import copy
import json
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import make_throw_golden as TG  # noqa: E402
import make_catch_golden as CG  # noqa: E402
from make_start_golden import START, Clock, Rec, mean  # noqa: E402
import collection as COL  # noqa: E402
import gamebot as G  # noqa: E402
import spin_stop as S  # noqa: E402

ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, "tests", "fixtures", "teams_golden.json.qz")
W, H = TG.W, TG.H
PLAIN = CG.PLAIN
jsonable = CG.jsonable
GAME = "com.nianticlabs.pokemongo"
MENU = G.MENU_BTN

ROWS = [
    {"speciesId": "lapras", "speciesName": "Lapras", "baseStats": {"atk": 165, "def": 174, "hp": 277}, "types": ["water", "ice"],
     "fastMoves": ["WATER_GUN", "ICE_SHARD"], "chargedMoves": ["ICE_BEAM", "SURF", "SKULL_BASH"]},
    {"speciesId": "swalot", "speciesName": "Swalot", "baseStats": {"atk": 140, "def": 159, "hp": 225}, "types": ["poison", "none"],
     "fastMoves": ["MUD_SHOT", "INFESTATION"], "chargedMoves": ["ICE_BEAM", "SLUDGE_BOMB"]},
    {"speciesId": "eevee", "speciesName": "Eevee", "baseStats": {"atk": 104, "def": 114, "hp": 146}, "types": ["normal", "none"],
     "family": {"evolutions": ["vaporeon"]}, "fastMoves": ["TACKLE", "QUICK_ATTACK"], "chargedMoves": ["SWIFT", "BODY_SLAM"]},
    {"speciesId": "vaporeon", "speciesName": "Vaporeon", "baseStats": {"atk": 205, "def": 161, "hp": 277}, "types": ["water", "none"],
     "fastMoves": ["WATER_GUN"], "chargedMoves": ["HYDRO_PUMP", "AQUA_TAIL"]},
    {"speciesId": "stunfisk_galarian", "speciesName": "Stunfisk (Galarian)", "baseStats": {"atk": 144, "def": 171, "hp": 240},
     "types": ["ground", "steel"], "fastMoves": ["MUD_SHOT"], "chargedMoves": ["ROCK_SLIDE", "EARTHQUAKE"]},
    {"speciesId": "pidgey", "speciesName": "Pidgey", "baseStats": {"atk": 85, "def": 73, "hp": 120}, "types": ["normal", "flying"],
     "fastMoves": ["TACKLE"], "chargedMoves": ["TWISTER"]},
]
TABLE = COL.species_table(ROWS)


def mon(sid, ivs, level, name=None):
    base = TABLE[sid]["base"]
    return {"sid": sid, "ivs": list(ivs), "cp": COL.cp_of(base, ivs, level), "hp": COL.hp_of(base, ivs, level),
            "name": name or TABLE[sid]["name"], "types": TABLE[sid]["types"]}


MONS = [
    mon("lapras", (2, 14, 15), 25.0),
    mon("swalot", (15, 15, 15), 20.5),
    mon("eevee", (7, 8, 10), 15.0),
    mon("stunfisk_galarian", (0, 13, 12), 30.0, "Galarian Stunfisk"),
    mon("lapras", (13, 12, 15), 31.0, "Nessie"),
    mon("pidgey", (15, 0, 5), 10.0),
]
NAME_CHARS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.'- "
CP_CHARS = "CPcp0123456789"
HP_CHARS = "0123456789/HP "

SPOTS = [(x, y) for x in (1450,) for y in (320, 620, 920, 1220, 1520, 1820)]


def marker(n):
    """A white square on the right: it makes two screens that are not the same look different to screen_changed()."""
    x, y = SPOTS[n % len(SPOTS)]
    shade = 255 - 9 * (n // len(SPOTS))
    return ["rect", x, y, 280, 280, [shade, shade, shade]]


def line(text, x, y):
    return [text, x, y, [[w, x + 120 * i, y] for i, w in enumerate(text.split())]]


def bars_ops(values):
    """The appraisal panel (as in tests/test_collection.py): three bars of three parts each."""
    ops = [["rect", 110, 1480, 520, 380, [255, 255, 255]], ["circle", 220, 1350, 150, -1, [80, 170, 245]]]
    x0, length, gap = 144, 450, 10
    part = (length - 2 * gap) / 3
    for i, v in enumerate(values):
        y = 1590 + i * 112
        colour = [120, 120, 225] if (i == 2 and v == 15) else [60, 160, 245]
        for p in range(3):
            a = int(x0 + p * (part + gap))
            ops.append(["rect", a, y - 9, int(a + part) - a + 1, 19, [222, 222, 222]])
        left = v
        for p in range(3):
            if left <= 0:
                break
            a = int(x0 + p * (part + gap))
            ops.append(["rect", a, y - 9, int(a + part * min(left, 5) / 5) - a + 1, 19, colour])
            left -= 5
    return ops


def cp_letters(white=True):
    """White blocks where 'CP 1234' stands (for the second reader of the CP), or none."""
    return [["rect", 560 + 110 * i, 150, 60, 90, [250, 250, 250]] for i in range(5)] if white else []


class Sim:
    """A phone with Pokémon GO and its storage."""

    def __init__(self, spec, world):
        self.p = spec["sim"]
        self.world = world
        self.screen = self.p.get("start", "map")
        self.keys = {}
        self.order = list(range(len(self.p.get("mons", MONS))))     # the storage now (the search changes it)
        self.cur = 0                                                  # which Pokémon is open
        self.talk = 0
        self.swipes = 0
        self.typed = ""
        self.tags = list(self.p.get("tags", []))
        self.tagged = False
        self.low = False

    def mons(self):
        return self.p.get("mons", MONS)

    def m(self):
        return self.mons()[self.order[self.cur]] if self.order else None

    # ---- what is on the screen
    def frame(self):
        s = self.screen
        if s in ("appraise", "page", "pmenu", "talk", "low", "pick", "picked"):
            key = (s, self.order[self.cur] if self.order else -1, self.talk if s == "talk" else 0)
        elif s == "storage":
            key = (s, tuple(self.order))
        elif s == "tags":
            key = (s, tuple(self.tags))
        elif s == "form":
            key = (s, self.typed)
        else:
            key = (s,)
        if key not in self.keys:
            self.keys[key] = len(self.world.frames)
            self.world.frames.append(self.build(key, len(self.keys) - 1))
        return self.keys[key]

    def build(self, key, n):
        s, p = key[0], self.p
        if s == "map":
            return {"pic": CG.map_screen()["pic"] + [marker(n)], "lines": []}
        if s == "menu":
            lines = [line(t, x, y) for t, x, y in p.get("menu_lines", [("POKEMON", 600, 1500), ("ITEMS", 1100, 1500)])]
            return {"pic": [PLAIN, marker(n)], "lines": lines}
        if s == "storage":
            lines = [line(t, x, 300) for t, x in p.get("tabs", [("TAGS", 300), ("POKEMON", 884), ("EGGS", 1400)])]
            lines.append(line("SEARCH", 884, 560))
            for i, k in enumerate(key[1][:6]):
                lines.append(line("CP%d" % self.mons()[k]["cp"], 300 + 580 * (i % 3), 620 + 500 * (i // 3)))
            if p.get("tab_misread"):
                lines = [line("T4G5 P0KEMQN EGG5", 884, 300)]
            return {"pic": [PLAIN, marker(n)], "lines": lines}
        if s == "tags":
            lines = [line("TAGS", 300, 300), line("POKEMON", 884, 300), line("EGGS", 1400, 300)]
            lines += [line(t.upper(), 500, 700 + 200 * i) for i, t in enumerate(key[1])]
            return {"pic": [PLAIN, marker(n)], "lines": lines}
        if s == "form":
            lines = [line("CREATE TAG", 884, 300), line("ENTER TAG NAME", 600, 563)]
            ops = [["fill", 248, 248, 248], marker(n)]
            if key[1]:
                lines.append(line(key[1].upper(), 600, 640))
                if p.get("done_text", True):
                    lines.append(line("D O N E", 884, 1828))
                ops.append(["rect", 566, 1745, 640, 165, [150, 205, 70]])
            return {"pic": ops, "lines": lines}
        k = key[1]
        mm = self.mons()[k] if k >= 0 else None
        page_lines = [line("CP %d" % mm["cp"], 884, 250), line(mm["name"].upper(), 884, 1150), line("%d / %d HP" % (mm["hp"], mm["hp"]), 884, 1280),
                      line(" / ".join(t.upper() for t in mm["types"]), 884, 1400)] if mm else []
        if s in ("page", "low", "pick", "picked"):
            if s == "page":
                lines = page_lines + [line("%d" % (p.get("candy", 120) + k), 700, 1560), line("CANDY", 700, 1640),
                                      line("%d" % (p.get("xl", 4) + k), 1100, 1560), line("CANDY XL", 1100, 1640),
                                      line("284.694", 400, 1760), line("STARDUST", 400, 1840)]
                if p.get("tag_on_page"):
                    lines.append(line("TAG", 300, 1100))
            elif s == "low":
                lines = [line(t, 600, 1300 + 200 * i) for i, t in enumerate(p.get("moves", ["Water Gun", "Ice Beam", "Surf"]))]
            elif s == "pick":
                lines = [line(t.upper(), 600, 500 + 200 * i) for i, t in enumerate(self.tags)]
            else:
                lines = [line(t.upper(), 600, 500 + 200 * i) for i, t in enumerate(self.tags)] + ([line("DONE", 884, 1900)] if p.get("pick_done", True) else [])
            return {"pic": [PLAIN, ["rect", 100, 1050, 1300, 900, [250, 250, 250]], marker(n)], "lines": lines}
        if s == "pmenu":
            lines = [line(t, 1300, 1300 + 150 * i) for i, t in enumerate(p.get("menu_words", ["TAG", "APPRAISE", "FAVORITE"]))]
            return {"pic": [PLAIN, marker(n)], "lines": lines}
        if s == "talk":
            return {"pic": [PLAIN, ["rect", 100, 1600, 1500, 400, [250, 250, 250]], marker(n)], "lines": page_lines}
        # the appraisal
        tess = dict(p.get("tess", {}).get(str(k), {}))
        tess.setdefault(CP_CHARS, "CP%d" % mm["cp"])
        tess.setdefault(NAME_CHARS, mm["name"])
        tess.setdefault(HP_CHARS, "%d / %d HP" % (mm["hp"], mm["hp"]))
        lines = page_lines if not p.get("no_lines") else []
        ops = [PLAIN] + cp_letters(p.get("white_cp", True)) + [["rect", 60, 1050, 1300, 1050, [250, 250, 250]]] + bars_ops(mm["ivs"]) + [marker(n)]
        return {"pic": ops, "lines": lines, "tess": tess}

    # ---- what a touch does
    def tap(self, x, y):
        s, p = self.screen, self.p

        def near(px, py, r=90):
            return abs(x - px) < r and abs(y - py) < r
        if s == "map":
            if near(*MENU):
                self.screen = "menu"
        elif s == "menu":
            if near(*MENU):
                self.screen = "map"
            elif abs(x - 600) < 150 and 1450 < y < 1800 and not p.get("menu_dead"):
                self.screen = "tags" if p.get("opens_tags") else "storage"
        elif s in ("storage", "tags"):
            if near(*MENU):
                self.screen = "map"
            elif abs(y - 300) < 60 and abs(x - 300) < 150:
                self.screen = "tags"
            elif abs(y - 300) < 60 and abs(x - 884) < 150:
                self.screen = "storage"
            elif s == "tags" and near(int(0.145 * W), int(0.885 * H)):
                self.screen, self.typed = "form", ""
            elif s == "storage" and self.order and (near(300, 790, 150) or near(int(0.205 * W), int(0.45 * H), 150)):
                self.cur, self.screen = 0, "page"
        elif s == "page":
            if near(int(0.88 * W), int(0.905 * H)):
                self.screen = "pmenu"
            elif near(300, 1100) and p.get("tag_on_page"):
                self.screen = "pick"
        elif s == "pmenu":
            words = p.get("menu_words", ["TAG", "APPRAISE", "FAVORITE"])
            for i, t in enumerate(words):
                if near(1300, 1300 + 150 * i):
                    if t == "APPRAISE":
                        self.screen, self.talk = "talk", 0
                        if p.get("talk", 1) == 0:
                            self.screen = "appraise"
                    elif t == "TAG":
                        self.screen = "pick"
        elif s == "talk":
            if near(884, int(0.80 * H), 200):
                self.talk += 1
                if self.talk >= p.get("talk", 1):
                    self.screen = "appraise"
        elif s == "pick":
            for i, t in enumerate(self.tags):
                if near(600, 500 + 200 * i, 60):
                    self.screen = "picked"
        elif s == "picked":
            if near(884, 1900, 60) or near(884, 1900, 200):
                self.tagged = True
                self.screen = "page"
        elif s == "form":
            if self.typed and (near(884, 1828, 120) or near(886, 1828, 120)):
                if len(self.typed) > p.get("max_len", 99):
                    pass                                                  # not taken: the form stays
                else:
                    self.tags.append(self.typed)
                    self.screen = "tags"

    def back(self):
        self.screen = {"map": "map", "menu": "map", "storage": "map", "tags": "map", "page": "storage", "pmenu": "page", "talk": "page",
                       "appraise": "page", "low": "storage", "pick": "page", "picked": "page", "form": "tags"}[self.screen]

    def swipe(self, x1, y1, x2, y2):
        if self.screen == "appraise" and x1 > x2:
            self.swipes += 1
            self.cur = min(self.cur + 1, len(self.order) - 1)
            if self.swipes == self.p.get("closes_after", -1):
                self.screen = "page"
        elif self.screen == "page" and y1 > y2:
            self.screen = "low"

    def adb(self, args):
        if len(args) == 2 and args[1].startswith("input text "):
            text = args[1][len("input text "):].strip("'").replace("%s", " ")
            if self.screen == "form":
                self.typed = text
            elif self.screen == "storage":
                found = self.p.get("search", {}).get(text)
                self.order = list(found) if found is not None else []


# ---------------------------------------------------------------------- the fake phone

def record(spec):
    Clock.t = START
    rec = Rec()
    Clock.rec = rec
    world = CG.World(spec)
    sim = Sim(spec, world) if "sim" in spec else None
    saved_g = {n: getattr(G, n) for n in ("time", "log", "save_async", "ocr_lines", "_tess_line", "_read_cp", "_read_cp_white", "_read_name",
                                           "_read_hp")}
    saved_s = {n: getattr(S, n) for n in ("time", "log", "tap", "back", "swipe", "screenshot", "quick_screenshot", "adb")}
    saved_col = {n: getattr(COL, n) for n in ("load_collection", "save_collection", "load_teams", "make_teams")}
    saved_species = dict(COL._species)
    state = {"c": copy.deepcopy(spec.get("collection", {}))}
    try:
        COL._species.clear()
        COL._species.update(TABLE)
        G.time = S.time = Clock
        G.log = S.log = lambda text: rec.add("log", text)
        G.save_async = lambda name, img: rec.add("save", name, world.index_of(img))

        def tap(x, y, ms=120):
            rec.add("tap", x, y)
            if sim:
                sim.tap(x, y)
        S.tap = tap

        def back():
            rec.add("back")
            if sim:
                sim.back()
        S.back = back

        def swipe(x1, y1, x2, y2, ms=300):
            rec.add("swipe", x1, y1, x2, y2, ms)
            if sim:
                sim.swipe(x1, y1, x2, y2)
        S.swipe = swipe

        def take(kind):
            def shot(on_grab=None):
                index = sim.frame()
                rec.add("shot", index, kind, False) if kind == "quick" else rec.add("shot", index, kind, False)
                return world.picture(index)
            return shot
        S.screenshot = take("real")
        S.quick_screenshot = take("quick")

        def adb(*args, binary=False):
            rec.add("adb", list(args), "", None)
            if sim:
                sim.adb(list(args))
            return ""
        S.adb = adb

        def ocr_lines(img, y0=0, y1=None, scale=1.0):
            f = world.frames[world.index_of(img)]
            lines = [ln for ln in f.get("lines", []) if ln[2] >= y0 and (y1 is None or ln[2] < y1)]
            rec.add("ocr", img.shape[0], img.shape[1], y0, y1, scale, mean(img), lines)
            return [tuple(ln[:3]) + ([tuple(w) for w in ln[3]],) for ln in lines]
        G.ocr_lines = ocr_lines

        reading = {"frame": None, "count": {}}

        def tess_line(img, chars):
            f = world.frames[reading["frame"]]
            said = f.get("tess", {}).get(chars, "")
            if isinstance(said, list):
                key = (reading["frame"], chars)
                i = reading["count"].get(key, 0)
                reading["count"][key] = i + 1
                said = said[min(i, len(said) - 1)]
            rec.add("tess", img.shape[0], img.shape[1], mean(img), chars, said)
            return said
        G._tess_line = tess_line

        def reader(name):
            original = saved_g[name]

            def read(img, *a):
                reading["frame"] = world.index_of(img)
                return original(img, *a)
            return read
        for name in ("_read_cp", "_read_cp_white", "_read_name", "_read_hp"):
            setattr(G, name, reader(name))

        COL.load_collection = lambda path=None, game=None: copy.deepcopy(state["c"])

        def save_collection(d, path=None, game=None):
            state["c"] = copy.deepcopy(jsonable(d))
            rec.add("save_collection", state["c"])
        COL.save_collection = save_collection
        COL.load_teams = lambda path=None, game=None: copy.deepcopy(spec.get("teams", {}))

        def make_teams(collection=None, *a, **k):
            rec.add("make_teams", len((collection or {}).get("mons") or []))
            return {}
        COL.make_teams = make_teams

        for call in spec["calls"]:
            rec.add("call", call["fn"], call.get("img"), None)
            try:
                fn = call["fn"]
                img = world.picture(call["img"]) if "img" in call else None
                if fn == "bars":
                    result = G._bars(img)
                elif fn == "green_button":
                    result = G._green_button(img)
                elif fn == "read_page":
                    lines = ocr_lines(img, 60, 2150)
                    result = G._read_page(img, lines)
                elif fn == "open_storage":
                    got = G._open_storage(call["tab"])
                    result = None if got is None else {"img": world.index_of(got[0]), "lines": [list(ln[:3]) for ln in got[1]]}
                elif fn == "scan_collection":
                    result = G.scan_collection(limit=call.get("limit"), search=call.get("search", ""), flag=call.get("flag"), game=GAME)
                elif fn == "make_league_tags":
                    result = G.make_league_tags(call["leagues"], GAME)
                elif fn == "tag_team_members":
                    result = G.tag_team_members(None, GAME)
                elif fn == "check_team":
                    result = G.check_team(GAME)
                else:
                    raise ValueError(call)
                rec.add("result", jsonable(result))
            except Exception as e:  # noqa: BLE001
                rec.add("raised", str(e))
            rec.add("state", jsonable(state["c"]))
        return rec.events
    finally:
        for n, v in saved_g.items():
            setattr(G, n, v)
        for n, v in saved_s.items():
            setattr(S, n, v)
        for n, v in saved_col.items():
            setattr(COL, n, v)
        COL._species.clear()
        COL._species.update(saved_species)


# ---------------------------------------------------------------------- the stories

def stories():
    out = []

    def add(name, calls, frames=None, **spec):
        spec.update(calls=calls, frames=frames if frames is not None else [])
        out.append({"id": name, "spec": spec})

    def call(fn, **kw):
        return dict({"fn": fn}, **kw)

    def sim(name, calls, collection=None, teams=None, **p):
        spec = {"collection": collection or {}}
        if teams is not None:
            spec["teams"] = teams
        add(name, calls, [], sim=p, **spec)

    # ---- the readers on drawn pictures
    for i, values in enumerate(([13, 12, 15], [0, 15, 14], [15, 0, 5], [7, 8, 10], [15, 15, 15], [0, 0, 0], [1, 2, 3], [14, 14, 14])):
        add("bars_%d" % i, [call("bars", img=0)], [{"pic": [PLAIN] + bars_ops(values)}])
    add("bars_none_on_white", [call("bars", img=0)], [{"pic": [["fill", 255, 255, 255]]}])
    add("bars_none_on_plain", [call("bars", img=0)], [{"pic": [PLAIN]}])
    add("bars_small_phone", [call("bars", img=0)], [{"pic": [PLAIN] + bars_ops([9, 4, 12]) + [["size", 1080, 1349]]}])
    add("green_button", [call("green_button", img=0)], [{"pic": [["fill", 248, 248, 248], ["rect", 566, 1745, 640, 165, [150, 205, 70]],
                                                                  ["circle", 884, 2030, 70, -1, [140, 130, 20]]]}])
    add("green_button_none", [call("green_button", img=0)], [{"pic": [["fill", 248, 248, 248]]}])
    page_tess = {CP_CHARS: "CP1987", NAME_CHARS: "Lapras .", HP_CHARS: "161 / 161 HP"}
    add("read_page", [call("read_page", img=0)], [{"pic": [PLAIN] + cp_letters() + bars_ops([2, 14, 15]),
                                                   "lines": [line("CP 1987", 884, 250), line("LAPRAS ~", 884, 1150), line("161 / 161 HP", 884, 1280),
                                                             line("WATER / ICE", 884, 1400)], "tess": page_tess}])
    add("read_page_white_cp", [call("read_page", img=0)], [{"pic": [PLAIN] + cp_letters() + bars_ops([2, 14, 15]),
                                                            "lines": [line("NESSIE", 884, 1150), line("WATER / ICE", 884, 1400)],
                                                            "tess": {CP_CHARS: ["CPx", "1987"], NAME_CHARS: "Nessie", HP_CHARS: "161/161"}}])
    add("read_page_nothing", [call("read_page", img=0)], [{"pic": [PLAIN], "lines": [], "tess": {}}])
    add("read_page_nickname_line", [call("read_page", img=0)], [{"pic": [PLAIN] + cp_letters(False),
                                                                 "lines": [line("CE P 0812", 884, 300), line("BOB 2", 884, 900), line("ICE", 884, 1400)],
                                                                 "tess": {NAME_CHARS: ". -"}}])
    add("read_page_name_on_its_own", [call("read_page", img=0)], [{"pic": [PLAIN] + cp_letters(),
                                                                   "lines": [line("VEE", 884, 1150)],
                                                                   "tess": {CP_CHARS: "C P 412", NAME_CHARS: "Eevee", HP_CHARS: "x"}}])

    # ---- the way to the storage
    sim("open_storage_pokemon", [call("open_storage", tab="POKEMON")])
    sim("open_storage_tags", [call("open_storage", tab="TAGS")])
    sim("open_storage_from_the_menu", [call("open_storage", tab="POKEMON")], start="menu")
    sim("open_storage_no_pokemon_in_the_menu", [call("open_storage", tab="POKEMON")], menu_lines=[("ITEMS", 1100, 1500), ("SHOP", 600, 1100)])
    sim("open_storage_dead_menu", [call("open_storage", tab="POKEMON")], menu_dead=True)
    sim("open_storage_tab_not_read", [call("open_storage", tab="POKEMON")], tabs=[("TAGS", 300), ("EGGS", 1400)])

    # ---- the scan
    sim("scan_first_5", [call("scan_collection", limit=5)])
    sim("scan_all_to_the_end", [call("scan_collection")],
        collection={"mons": [{"id": "pidgey-1-1-1-1", "species": "pidgey", "cp": 1, "ivs": [1, 1, 1]},
                             {"id": "lapras-%d-2-14-15" % MONS[0]["cp"], "species": "lapras", "shadow": True, "candy": 99, "cp": 1}]})
    sim("scan_keeps_old_without_new", [call("scan_collection")], collection={"mons": [{"id": "x", "species": "lapras"}]}, mons=[], start="map")
    sim("scan_new_of_the_week", [call("scan_collection", search="age0-7")], search={"age0-7": [2, 3]},
        collection={"mons": [{"id": "old-1", "species": "swalot"}]})
    sim("scan_flag_shadow", [call("scan_collection", flag="shadow")], search={"shadow": [1, 4]},
        collection={"mons": [{"id": "swalot-%d-15-15-15" % MONS[1]["cp"], "species": "swalot"},
                             {"id": "lapras-%d-13-12-15" % MONS[4]["cp"], "species": "lapras"}, {"id": "eevee-1-0-0-0", "species": "eevee"}]})
    sim("scan_appraisal_closes", [call("scan_collection", limit=4)], closes_after=2, talk=2)
    sim("scan_no_appraise_in_the_menu", [call("scan_collection", limit=3)], menu_words=["FAVORITE", "TRANSFER"])
    sim("scan_the_professor_never_stops", [call("scan_collection", limit=3)], talk=99)
    sim("scan_cp_not_read", [call("scan_collection", limit=3)], tess={"0": {CP_CHARS: "C"}, "1": {CP_CHARS: "C"}}, white_cp=False)
    sim("scan_nothing_read_to_the_end", [call("scan_collection")], tess={str(i): {CP_CHARS: "?"} for i in range(6)}, white_cp=False,
        mons=MONS[:2])
    sim("scan_a_twin", [call("scan_collection")], mons=[MONS[0], MONS[1], MONS[0], MONS[2]])
    sim("scan_storage_does_not_open", [call("scan_collection", limit=2)], menu_dead=True)
    sim("scan_the_white_cp", [call("scan_collection", limit=2)], tess={"0": {CP_CHARS: ["x", "%d" % MONS[0]["cp"]]}})
    sim("scan_name_misread", [call("scan_collection", limit=2)], tess={"0": {NAME_CHARS: "Lapros"}, "1": {NAME_CHARS: ""}}, no_lines=True)

    # ---- the tags of the leagues
    leagues = [{"title": "Great League: Mega Edition", "cap": 1500, "cup": "mega"}, {"title": "Ultra League", "cap": 2500, "cup": "all"},
               {"title": "2026 GO LAIC Cup: Great League Edition Extra Long Name", "cap": 1500, "cup": "laic"}]
    sim("tags_made", [call("make_league_tags", leagues=leagues)], start="map", tags=["Ultra League"], max_len=40,
        collection={"mons": []})
    sim("tags_all_there", [call("make_league_tags", leagues=leagues[:2])], tags=["Great League: Mega Edition", "Ultra League"])
    sim("tags_no_done_text", [call("make_league_tags", leagues=leagues[:1])], done_text=False)
    sim("tags_none", [call("make_league_tags", leagues=[])])
    sim("tags_storage_does_not_open", [call("make_league_tags", leagues=leagues[:1])], menu_dead=True)

    # ---- the members of the teams
    def entry(k):
        mm = MONS[k]
        return {"mon": {"id": "%s-%d-%d-%d-%d" % (mm["sid"], mm["cp"], *mm["ivs"]), "name": mm["name"], "species": mm["sid"], "cp": mm["cp"]}}
    teams = {"leagues": [{"title": "Great League"}, {"title": "Ultra League"}],
             "teams": {"Great League": {"team": [entry(0), entry(3)], "reserves": [entry(2)]},
                       "Ultra League": {"team": [entry(1)], "reserves": []}}}     # (in the order of the leagues, as make_teams() writes them)
    owned = {"mons": [dict(e["mon"], ivs=MONS[k]["ivs"]) for k, e in ((k, entry(k)) for k in (0, 1, 2, 3))],
             "tags": {"Great League": "Great League"}}
    search = {"%s&cp%d" % (TABLE[MONS[k]["sid"]]["name"].split(" (")[0], MONS[k]["cp"]): [k] for k in range(len(MONS))}
    search.update({"%s&cp%d" % (TABLE[MONS[k]["sid"]]["name"], MONS[k]["cp"]): [k] for k in range(len(MONS))})
    sim("tag_members_menu", [call("tag_team_members")], teams=teams, collection=owned, search=search, tags=["Great League", "Ultra League"])
    sim("tag_members_on_the_page", [call("tag_team_members")], teams=teams, collection=owned, search=search, tags=["Great League", "Ultra League"],
        tag_on_page=True)
    sim("tag_members_tag_missing", [call("tag_team_members")], teams=teams, collection=owned, search=search, tags=["Something Else"])
    sim("tag_members_no_tag_button", [call("tag_team_members")], teams=teams, collection=owned, search=search, menu_words=["APPRAISE"])
    sim("tag_members_no_done", [call("tag_team_members")], teams=teams, collection=owned, search=search, tags=["Great League", "Ultra League"],
        pick_done=False)
    sim("check_team", [call("check_team")], teams=teams, collection=owned, search=search)
    sim("check_team_no_moves", [call("check_team")], teams=teams, collection=owned, search=search, moves=["Nothing here"])
    sim("check_team_nothing", [call("check_team")], teams={}, collection=owned, search=search)
    return out


def all_stories():
    return stories()


def capture():
    return {"start": START, "species": ROWS, "game": GAME, "now": Clock.strftime("%Y-%m-%d %H:%M"),
            "cases": [dict(c, events=record(c["spec"])) for c in all_stories()]}


def text(doc=None):
    return json.dumps(doc if doc is not None else capture(), sort_keys=True, separators=(",", ":"), allow_nan=False)


def pack(data):
    raw = data.encode()
    return struct.pack(">I", len(raw)) + zlib.compress(raw, 9)


def unpack(blob):
    return zlib.decompress(blob[4:]).decode()


def check():
    stored = json.loads(unpack(open(OUT, "rb").read()))
    now = json.loads(text())
    if now != stored:
        bad = [c["id"] for c, o in zip(now["cases"], stored["cases"]) if c != o]
        print("the file is not what the code does now: %s" % ", ".join(bad[:10]))
        return 1
    return 0


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    if args.check:
        sys.exit(check())
    data = text()
    with open(OUT, "wb") as f:
        f.write(pack(data))
    doc = json.loads(data)
    print("wrote %s: %d stories, %d events" % (OUT, len(doc["cases"]), sum(len(c["events"]) for c in doc["cases"])))


if __name__ == "__main__":
    main()
