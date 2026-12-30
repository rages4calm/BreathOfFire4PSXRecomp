"""Drive and play a debug build of the game for testing: hidden, silent, one step at a time.

Only for testing: it needs the debug build (`tools/build.py --mode debug`), never a release.
The work folder holds saves, states and pictures, which are game data: keep it outside the repo.
Addresses marked (map) are facts from the documentation of github.com/plaught-armor/bof4-recomp.
"""
from __future__ import annotations

from collections import deque
import json
import os
from pathlib import Path
import re
import shutil
import socket
import struct
import subprocess
import time

import cubes
from ground import WAYS, Ground
import minigames
import tower

BUTTONS = {n: 1 << i for i, n in enumerate(
    "SELECT L3 R3 START UP RIGHT DOWN LEFT L2 R2 L1 R1 TRIANGLE CIRCLE CROSS SQUARE".split())}

# (map) all of these
GAME_MODE, FIELD_STATE = 0x80114850, 0x80114870        # mode: see MODES; field state: 0 walking, 2 a message, 4 a map change
GAME_FRAME, MAP_REQUEST = 0x80116B20, 0x80116BC4
MAP, SECTION, BLOCK = 0x8011C944, 0x8011C946, 0x8011C954
GOING_TO = 0x80116BC4                                  # where a map change leads: map, x, z, section, facing
HEADER = 0x80116BE8                                    # the map's code: exits, people, scripts
OBJECTS, LEADER = 0x80116FB0, 0x801172AF               # the party on the map, 0xFC bytes each; which one walks in front
PARTY, ORDER = 0x8011B6B4, 0x8011AD88                  # who is in the party; who walks in front, then the back row
PEOPLE, THINGS = 0x801172B0, 0x801192CC                # 32 of 200 bytes, 32 of 156 bytes
FIELD_FLAGS, STEPS_LEFT = 0x801172AA, 0x801172A7       # flag 0x2000: no random battles
ACTIONS, CAMERA_YAW = 0x80116D84, 0x8013818E           # which button does what; which way "up" is
RUIN = 0x498                                            # where Fou-Lu waits at the end
BOX = 0x8011DECC                                       # the open text box
STORY = 0x8011B7D0                                     # one word of progress for each part of the story
TENT = 0x21E                                           # inside the tent of a camp
MENU_UP = 0x8011A94A                                   # bit 0: the compass is hidden, by a menu; or with bit 4 too, by the story
SAVED, SAVED_SIZE = 0x8011A94C, 0x1700                 # what a save file holds after its 0x180-byte card header
CHEST = 9                                               # the type of a person that is really a treasure chest
TRAP = 26                                               # and of a thing that is a bear trap: Kyria is full of them
BATTLE, ENEMIES, FIGHTERS = 0x8011DED4, 0x801C6EC0, 0x801C79B8
WORLD, NODES, NODE = 0x805, 0x800FAE9C, 0x8011B728      # the world map, its 108 places of 20 bytes, the one the party is at
MODES = {1: "loading", 2: "field", 3: "menu", 4: "message", 5: "battle", 6: "turning", 7: "shop", 8: "inn", 10: "manillo"}

# The robot thinks in the American buttons. The Japanese game has another one for each of these jobs (its own table at ACTIONS says so).
# A few small games look at the button itself, the same one in both games: "!CIRCLE" is really that one.
JAPAN_PAD = {"CROSS": "CIRCLE", "TRIANGLE": "CROSS", "SQUARE": "TRIANGLE", "CIRCLE": "SQUARE"}
WAITING = 0x8011B898                                    # who stays behind while the party is split: their map, +3 the first of them
PAD = "L2 R2 L1 R1 TRIANGLE CIRCLE CROSS SQUARE SELECT L3 R3 START UP RIGHT DOWN LEFT".split()     # the game's own bit order
ARROWS = ("UP",), ("UP", "RIGHT"), ("RIGHT",), ("DOWN", "RIGHT"), ("DOWN",), ("DOWN", "LEFT"), ("LEFT",), ("UP", "LEFT")


class Stuck(RuntimeError):
    pass


def japan():
    """Where a thing of the American game lies in the Japanese one. What our source names is in src/japan_where.inc; the rest of the memory in
    front of the program, and the part that stays loaded, lie 32 KB lower."""
    text = (Path(__file__).resolve().parents[2] / "src/japan_where.inc").read_text(encoding="utf-8")
    known = {int(a, 16): int(b, 16) for a, b in re.findall(r"\{(0x\w+), (0x\w+)\}", text)}
    # what only the robot reads: the sandflier's ride and the contest in Sarai
    known.update({0x801F745C: 0x801F7428, 0x801F7588: 0x801F7554, 0x801F7BE4: 0x801F7BB0, 0x8014A8A0: 0x80142524, 0x80153A3C: 0x8014BD68, 0x80153958: 0x8014BC84})

    def there(address):
        if address in known:
            return known[address]
        return address - 0x8000 if 0x80024000 <= address < 0x80139598 or 0x8018D800 <= address < 0x801AA000 else address
    return there


def plain(raw):
    """A text of the game without the codes that take something after them: 17 a face (2), 18 a second box (2), 0C where the
    box goes (1), 04 the name of one of the party (1)."""
    return re.sub(rb"\x17..|\x18..|\x0c.|\x04.", lambda m: b"*" if m[0][0] == 4 else b"", raw, flags=re.S)


class Game:
    PEOPLE = PEOPLE

    def __init__(self, exe, disc, work, load=None):
        self.walls, self.said, self.peace = {}, [], False       # peace: no random battles
        self.trod = set()                                       # every cell walked over: (map, section, x, z, floor)
        self._ground = None, None
        self.answer, self.asked = 0, []                         # which option play_on() picks when it has tried them all; what was asked
        self.wish = None                                        # the answer to give if it is on offer, as when asking a lift for a floor
        self.talks, self.quiz = {}, 0                           # which answers led where; 1 if the last talk has more to try, 2 for a chain
        self.rested = None                                      # how far the story was when the party last rested in a tent
        self.work = Path(work).resolve()
        for name in ("cards", "data", "shots", "states"):
            (self.work / name).mkdir(parents=True, exist_ok=True)
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            self.port = s.getsockname()[1]
        exe = Path(exe).resolve()
        self.there = japan() if "Japan" in exe.name else lambda address: address
        self.pad = JAPAN_PAD if "Japan" in exe.name else {}
        env = dict(os.environ, PSX_X_DEBUG_PAUSE="1", SDL_AUDIODRIVER="dummy",
                   # a controller somebody plays another game with must not press buttons here
                   SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001", SDL_JOYSTICK_HIDAPI="0", SDL_XINPUT_ENABLED="0")
        self.log = open(self.work / "game.log", "w")
        flags = subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0
        self.process = subprocess.Popen(
            [str(exe), "--hidden-window", "--no-launcher", "--game", "game_japan.toml" if "Japan" in exe.name else "game.toml", "--disc", str(Path(disc).resolve()),
             "--data-dir", str(self.work / "data"), "--memcard-dir", str(self.work / "cards"), "--debug-port", str(self.port)],
            cwd=exe.parent, env=env, stdout=self.log, stderr=subprocess.STDOUT, creationflags=flags)
        self._tie()
        try:
            self._connect()
            self.cmd("turbo", enabled=1)
            self.frame = self.cmd("pause")["frame"]
            if load:
                self.load(load)
        except BaseException:
            self.close()
            raise

    def _tie(self):
        """Windows: the game ends with this script, however the script ends."""
        if os.name != "nt":
            return
        import ctypes
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.CreateJobObjectW.restype = ctypes.c_void_p
        info = (ctypes.c_byte * 144)()
        struct.pack_into("<I", info, 16, 0x2000)     # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        self._job = ctypes.c_void_p(kernel.CreateJobObjectW(None, None))
        if not (kernel.SetInformationJobObject(self._job, 9, info, 144) and
                kernel.AssignProcessToJobObject(self._job, ctypes.c_void_p(int(self.process._handle)))):
            print("warning: the game may outlive this script")

    def _connect(self):
        end = time.monotonic() + 30
        while time.monotonic() < end:
            if self.process.poll() is not None:
                raise Stuck(f"the game closed with code {self.process.returncode}, see game.log")
            try:
                return self.cmd("frame")
            except OSError:
                time.sleep(0.1)
        raise Stuck("no answer from the debug server")

    def cmd(self, command, **fields):
        """One command. The server takes one per connection."""
        with socket.create_connection(("127.0.0.1", self.port)) as s:
            s.settimeout(40)            # set after connecting: a connect with a time limit costs 15 ms on Windows
            s.sendall((json.dumps(dict(id=1, cmd=command, **fields)) + "\n").encode())
            parts = []
            while not (parts and parts[-1].endswith(b"\n")):
                data = s.recv(1 << 20)
                if not data:
                    break
                parts.append(data)
        if not parts:
            raise Stuck(f"{command}: no reply, see game.log")
        reply = json.loads(b"".join(parts))
        if not reply.get("ok"):
            raise Stuck(f"{command}: {reply.get('error') or reply.get('err')}")
        return reply

    def close(self):
        try:
            self.cmd("quit")
            self.process.wait(10)
        except Exception:
            self.process.kill()          # the process this object started, nothing else
            self.process.wait(10)
        self.log.close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    # --- time and buttons -------------------------------------------------------------------
    def step(self, frames=1, *buttons):
        mask = 0xFFFF
        for b in buttons:
            mask &= ~BUTTONS[b[1:] if b[0] == "!" else self.pad.get(b, b)]
        while frames > 0:
            now = min(frames, 1000)
            self.frame = self.cmd("step", frames=now, buttons=f"0x{mask:04X}", wait=True)["frame"]
            frames -= now

    def tick(self, n=1, *buttons):
        """Let the game think n times: once every two frames, or three when it is late. What is pressed counts at once."""
        for _ in range(n):
            count = self.u32(GAME_FRAME)
            for _ in range(8):
                self.step(1, *buttons)
                if self.u32(GAME_FRAME) != count:
                    break

    def tap(self, button, hold=4, wait=8):
        self.step(hold, button)
        self.step(wait)

    # --- memory -----------------------------------------------------------------------------
    def read(self, address, size):
        address = self.there(address)
        return bytes.fromhex(self.cmd("read_ram", addr=f"0x{address:08X}", len=size)["hex"])

    def memory(self):
        """All two megabytes of it."""
        return b"".join(bytes.fromhex(self.cmd("read_ram", addr=f"0x{0x80000000 + i:08X}", len=0x8000)["hex"]) for i in range(0, 0x200000, 0x8000))

    def write(self, address, data):
        address = self.there(address)
        for i in range(0, len(data), 1024):
            self.cmd("write_bulk", addr=f"0x{address + i:08X}", hex=data[i:i + 1024].hex())

    def u8(self, a): return self.read(a, 1)[0]
    def u16(self, a): return struct.unpack("<H", self.read(a, 2))[0]
    def u32(self, a): return struct.unpack("<I", self.read(a, 4))[0]

    # --- how much ran uncompiled --------------------------------------------------------------
    def uncompiled(self, top=12):
        """Instructions that ran in the slow way so far, their share of all, and where most of them were."""
        slow = self.cmd("dirty_ram_stats")
        cycles = self.cmd("hr_counters")["cycles"]       # about one instruction each: close enough for a share
        places = sorted(slow.get("per_pc", []), key=lambda p: -p["insns"])[:top]
        return slow["insns_run"], slow["insns_run"] / max(cycles, 1), [(p["pc"], p["insns"]) for p in places]

    # --- pictures and states ----------------------------------------------------------------
    def shot(self, name):
        """Save the picture. None: the game has the screen switched off (it does while loading)."""
        path = self.work / "shots" / f"{name}.png"
        for command in "screenshot_hires", "screenshot":          # movies: only the plain picture can be read
            try:
                self.cmd(command, path=path.as_posix())
                return path
            except Stuck as e:
                if "display disabled" in str(e):
                    return None
                error = e
        raise error

    def _slot(self, op):
        before = self.cmd("savestate_status")["generation"]
        self.cmd("savestate", op=op, slot=0)
        for _ in range(500):            # while the program starts the game cannot be saved for some seconds
            self.step(1)
            now = self.cmd("savestate_status")
            if now["generation"] != before:
                if not now["last_ok"]:
                    raise Stuck(f"state {op} was refused")
                return
        raise Stuck(f"state {op} never happened")

    def _slot_file(self):
        found = self._slot_files()
        if not found:
            raise Stuck("no state file")
        return found[-1]

    def _slot_files(self):
        """The states of this slot, the newest last. Not in data: a hundred thousand HD pictures may lie there. Not the auto save."""
        return sorted((p for p in (self.work / "cards").rglob("*.pst") if "auto" not in p.relative_to(self.work).parts), key=lambda p: p.stat().st_mtime)

    def save(self, name):
        self._slot("save")
        shutil.copy2(self._slot_file(), self.work / "states" / f"{name}.pst")

    def load(self, name):
        if not self._slot_files():
            self._slot("save")          # makes the slot file, so its place is known
        shutil.copy2(self.work / "states" / f"{name}.pst", self._slot_file())
        self._slot("load")

    # --- what is going on ---------------------------------------------------------------------
    def state(self):
        mode = self.u16(GAME_MODE)
        lead = self.u8(LEADER)
        o = self.read(OBJECTS + lead * 0xFC, 32)
        x, h, z = (v / 65536 for v in struct.unpack_from("<iii", o, 12))
        # no compass while the leader stands there by himself: a menu. While the story leads him (o[4] is 2) it is a scene
        field = self.u8(FIELD_STATE)
        menu = self.u8(MENU_UP) & 0x11 == 1 and o[4] != 2 and self.u16(MAP) not in minigames.BARE
        # o[4] 8: standing around, stretching. A scene without the party leaves it at 0, 0, not shown (o[0] bit 1)
        return dict(mode=MODES.get(mode, mode), field=field, map=self.u16(MAP), section=self.u8(SECTION), leader=lead,
                    x=x, z=z, h=h, layer=o[24], menu=menu, at=(int(x), int(z)),
                    free=mode == 2 and field == 0 and o[4] in (1, 8) and not menu and ((x, z) != (0, 0) or bool(o[0] & 2))
                    and self.u16(MAP) != minigames.crane.MAP)

    def story(self):
        """The parts of the story begun so far: {part: bits done}."""
        words = struct.unpack("<42I", self.read(STORY, 168))
        return {i: [b for b in range(32) if w >> b & 1] for i, w in enumerate(words) if w}

    def text(self):
        """The text in the open box, without its control codes."""
        box = self.u32(BOX)
        if box >> 16 != 0x8011:
            return ""
        at = self.u32(box + 12)
        raw = plain(self.read(at, 400)).split(b"\0")[0] if at >> 21 == 0x400 else b""
        return "".join(chr(c) if 32 <= c < 127 else " " if c in (1, 2) else "" for c in raw)

    def choice(self):
        """The options of the question on the screen and the one the cursor is on, or None."""
        for _ in range(30):
            box = self.u32(BOX)
            if box >> 16 != 0x8011:
                return None
            b = self.read(box, 0x30)
            at = struct.unpack_from("<I", b, 12)[0]
            if at >> 21 != 0x400:
                return None
            raw = plain(self.read(at, 120))
            if b[0] == 4 and raw[0] == 0x14:                    # the answers come in a second box, over what was just said
                raw = raw[2:]
            elif self.u8(at - 4) != 0x14:                       # 0x14 begins a choice
                return None
            if b[0] in (2, 4) and b[1]:
                break
            self.step(1)                     # it is still opening, and a button pressed now would be the answer
        else:
            return None
        raw = re.sub(rb"\x09..", b"*", raw, flags=re.S)         # 9, number, kind: the name of an item
        options = raw.split(b"\0")[0].split(b"\1")
        return (["".join(chr(c) for c in o if 32 <= c < 127) for o in options], b[0x2B]) if len(options) > 1 else None

    def reply(self, option):
        """Pick this option of the question on the screen (0 is the first)."""
        for _ in range(12):
            asked = self.choice()
            if not asked or asked[1] == min(option, len(asked[0]) - 1):
                break
            self.tap("DOWN", 4, 8)
        self.tap("CROSS", 4, 20)

    def people(self):
        """Everyone and everything standing on this map."""
        rows = []
        for kind, base, size in ("person", PEOPLE, 200), ("thing", THINGS, 156):
            pool = self.read(base, size * 32)
            for i in range(32):
                o = pool[i * size:(i + 1) * size]
                if o[0]:
                    x, h, z = (v / 65536 for v in struct.unpack_from("<iii", o, 12))
                    message = struct.unpack_from("<H", o, 192)[0] if size == 200 else 0xFFFF
                    rows.append(dict(kind=kind, slot=i, type=o[1], x=x, z=z, h=h, layer=o[24], message=message,
                                     talks=message != 0xFFFF, flags=o[0]))
        return rows

    def exits(self):
        """The ways out of this section: where to, the cells that lead there, and the floor when it is only for one."""
        rows, at = [], self.u32(self.u32(self.u32(HEADER)) + 4 * self.u8(SECTION))
        for i in range(64) if at else ():     # a section that only a lift leads out of has no list
            to, section, flags, x, z, ax, az, count, facing = struct.unpack("<HBBBBhhBB", self.read(at + 12 * i, 12))
            if to == 0xFFFF:
                break
            rows.append(dict(to=to, section=section, floor=flags >> 4 & 7 if flags & 0x80 else None, cells=[(x, z + n) if flags & 1 else (x + n, z) for n in range(count)],
                             arrive=(ax / 256, az / 256)))
        return rows

    # --- the ground ---------------------------------------------------------------------------
    def ground(self, layer=None):
        """The walking codes of one layer of this section, as (width, height, codes)."""
        block, layer = self.u32(BLOCK), self.state()["layer"] if layer is None else layer
        shape = self.read(block + self.u32(block + 0xC4 + 4 * (self.u8(SECTION) + layer)), 4)
        w, h = struct.unpack("<HH", self.read(block + self.u32(block + 4 + 4 * shape[0]), 4))
        w, h = 2 * w, 2 * h
        codes = b"".join(self.read(block + self.u32(block + 0xA4 + 4 * shape[1]) + i, min(4096, w * h - i)) for i in range(0, w * h, 4096))
        return w, h, codes

    def draw(self):
        """The ground around the party as text, to look at while writing a route."""
        w, h, codes = self.ground()
        s, there = self.state(), {(round(p["x"]), round(p["z"])): "&" if p["talks"] else "o" for p in self.people()}
        there[int(s["x"]), int(s["z"])] = "@"
        return "\n".join(f"{z:3} " + "".join(f"{there.get((x, z), '')}." [:1] + " " if (x, z) in there or not codes[z * w + x]
                                             else "##" if codes[z * w + x] == 0x10 else f"{codes[z * w + x]:02x}" for x in range(w)) for z in range(h))

    def _search(self, goals=None):
        """Everywhere the party can walk to: {place: (place before it, direction)}. With goals, (x, z) or (x, z, floor):
        until one is reached."""
        s, everyone = self.state(), self.people()
        people = [p for p in everyone if p["kind"] == "person"]
        key, start = (s["map"], s["section"], *(round(p["h"], 1) for p in people if p["type"] == 0)), (*s["at"], s["layer"])
        if s["map"] in minigames.FEN:        # one can walk over the snakes, so it matters where they lie
            key += tuple((round(p["x"]), round(p["z"])) for p in everyone if p["kind"] == "thing" and p["type"] == minigames.SNAKE)
        # lock gates and floating boxes can be walked on, wherever they are now; behind a sluice (77) the water has another height
        key += tuple((round(p["x"]), round(p["z"]), round(p["h"])) for p in everyone if p["type"] == 128 or p["kind"] == "thing" and (55 <= p["type"] <= 57 or p["type"] == 77))
        # one copy of the memory will do until the map changes, or the ground does: a handle turned, a bridge gone, a crate let down
        if self._ground[0] != key or self._ground[1].floor(s["layer"]) != self.ground():
            self._ground = key, Ground(self.memory(), self.there)
        shut = {(round(p["x"]), round(p["z"]), p["layer"]) for p in people if p["flags"] & 10 == 10 or p["type"] == CHEST}      # bit 1: drawn; who is not can be walked through
        shut |= {(round(p["x"]), round(p["z"]), n) for p in everyone if p["kind"] == "thing" and p["type"] == TRAP for n in (0, 1)}
        walls = self.walls.setdefault(key, set())
        came, queue, rides = {start: None}, deque([start]), minigames.rides(s)
        while queue:
            at = queue.popleft()
            if goals and (at in goals or at[:2] in goals):
                return came, at
            for n, d in self._ground[1].steps(at, goals or (), shut, walls):
                if n not in came:
                    came[n] = at, d
                    queue.append(n)
            for n in rides.get(at, ()):
                if n not in came:
                    came[n] = at, 24
                    queue.append(n)
        return came, None

    def path(self, *goals):
        """The way to the nearest of these cells: a list of directions (8 more for a jump, 16 for a ladder, 24 a ride), or None."""
        came, at = self._search(set(goals))
        way, self.over = [], []              # and the places it leads over
        while at and came[at]:
            self.over.insert(0, at)
            at, d = came[at]
            way.append(d)
        return way[::-1] if at else None

    def reach(self):
        """Every cell the party can walk to from here."""
        return {p[:2] for p in self._search()[0]}

    def doors(self, cells, floor=None):
        """These cells of a way out, on the floors where they are one and can be walked to: [(x, z, floor)]."""
        came, there = self._search()[0], self._ground[1].code
        return [(x, z, n) for x, z in cells for n in {p[2] for p in came} if floor in (None, n) and there((x, z, n)) >> 4 == 10
                and any((x + a, z + b, n) in came for a, b in ((0, 0), *WAYS))]

    def gates(self):
        """Doorways the map's list of exits does not have, such as the way onto a lift: [(its cell, where to stand, which way to go)]."""
        came, known, out = self._search()[0], {c for e in self.exits() for c in e["cells"]}, []
        for n in {p[2] for p in came}:
            w, h, codes = self._ground[1].floor(n)
            for c in ((i % w, i // w) for i, code in enumerate(codes) if code >> 4 == 10):
                sides = [(side, d) for d in range(0, 8, 2) if (side := (c[0] - WAYS[d][0], c[1] - WAYS[d][1], n)) in came]
                if sides and c not in known:
                    out.append((c, *sides[0]))
        return out

    def sights(self):
        """What can be looked at or opened: [(its cell, where to stand (x, z, floor), which way to look)]."""
        came, out = self._search()[0], []
        for n in {p[2] for p in came}:
            w, h, codes = self._ground[1].floor(n)
            for c in ((i % w, i // w) for i, code in enumerate(codes) if code == 0x50):
                out += [(c, side, d) for d in range(0, 8, 2) if (side := (c[0] - WAYS[d][0], c[1] - WAYS[d][1], n)) in came]
        return out

    def heights(self):
        """How high the ground is at every cell the party can walk to: {(x, z, floor): height in cells}."""
        came = self._search()[0]
        return {p: self._ground[1].height(p) / 65536 for p in came}

    # --- walking ------------------------------------------------------------------------------
    def button(self, action):
        """The button that does something now: 0 confirm, 1 cancel, 2 action, 3 menu, 4 dash, 5 and 6 turn the camera."""
        return "!" + PAD[self.u16(ACTIONS + 2 * action).bit_length() - 1]

    def arrows(self, way):
        """What to press to go one of the eight WAYS, with the camera as it is."""
        return ARROWS[(way - round(self.u16(CAMERA_YAW) / 0x200)) % 8]

    def quiet(self):
        """No random battles, if that is wanted: the steps left to the next one stay high."""
        if self.peace:
            self.write(STEPS_LEFT, b"\x40")

    def run(self, way, cells):
        """Dash this many cells in one direction. Returns how many it was, or None when something else began."""
        self.ran = way
        s = now = self.state()
        slow = (s["map"], s["section"]) == cubes.ROOM        # there the button for dashing works the switches
        keys = *([] if slow else [self.button(4)]), *self.arrows(way)
        for _ in range(12):                  # turning round takes a moment
            self.step(2, *keys)
            now = self.state()
            if (now["x"], now["z"]) != (s["x"], s["z"]) or not now["free"]:
                break
        else:
            self.step(8)
            return 0
        self.step((16 if slow else 8) * (cells - 1), *keys)  # one step takes 8 frames, 16 without dashing
        for _ in range(30):
            was, now = now, self.state()
            if not now["free"]:
                return None
            if now["x"] % 1 == 0 == now["z"] % 1 and (now["x"], now["z"]) == (was["x"], was["z"]):
                break                        # standing still, not between two steps
            self.step(5)
        return round(max(abs(now["x"] - s["x"]), abs(now["z"] - s["z"])))

    def jump(self, way):
        """Keep walking at a ledge until the party has jumped. True across, False when nothing happens, None when something else began."""
        start = self.state()["at"]
        for _ in range(40):
            self.step(5, *self.arrows(way))
            if self.u8(OBJECTS + self.u8(LEADER) * 0xFC + 4) == 2:
                break
        for _ in range(60):
            self.step(5)
            now = self.state()
            if now["mode"] != "field" or now["field"]:
                return None
            if now["free"]:
                return now["at"] != start
        return None

    def waiting(self):
        """Who stays behind while the party walks in two groups (SELECT changes over), or None."""
        here, bits = self.state()["map"], self.story().get(3, ())
        first = here == minigames.MIST and 8 in bits and 9 not in bits      # nobody is on record before the first change
        return self.u8(WAITING + 3) if first or here != minigames.MIST and self.u16(WAITING) == here else None

    def climb(self, way):
        """Up or down a ladder. True there, False when nothing happens, None when something else began."""
        start = now = self.state()
        ground, here = self._ground[1], (*start["at"], start["layer"])
        keys = ["UP"] if ground.height(ground.beside(here, way)) > ground.height(here) else ["DOWN"]
        for i in range(200):
            if i > 40 and now["at"] == start["at"] and now["free"]:
                break                        # it never got on
            on = self.u8(OBJECTS + self.u8(LEADER) * 0xFC + 4) == 9      # there UP is up, wherever the camera looks from
            self.step(5, *(keys if on else self.arrows(way)))
            now = self.state()
            if now["mode"] != "field" or now["field"]:
                return None
            if now["free"] and now["at"] != start["at"] and now["x"] % 1 == 0 == now["z"] % 1:
                return True
        return False

    def _blocked(self, s, way):
        """Remember a step that did not work, and look at the ground afresh: a bridge may be gone. Not when nobody may walk
        just now, as while a snake crosses the swamp."""
        if self.u16(FIELD_FLAGS) & 0x40:
            for _ in range(200):
                self.step(5)
                if not self.u16(FIELD_FLAGS) & 0x40:
                    break
            self._ground = None, None
            return
        self.walls[self._ground[0]].add(((*s["at"], s["layer"]), way))
        self._ground = None, None

    def go(self, *goals, tries=120):
        """Walk to any of these cells, (x, z) or (x, z, floor). True there, False without a way, None when something else began."""
        slowly, slips = 0, set()
        for _ in range(8):                   # still gliding into a cell: a direction pressed now would go unheard
            if all(float(self.state()[k]).is_integer() for k in "xz"):
                break
            self.step(4)
        for _ in range(tries):
            way = self.path(*goals)
            if way is None:
                return False
            if not way:
                return True
            if minigames.niches(self, self.state(), goals) is not False:
                continue
            self.quiet()
            s, n = self.state(), next((i for i, d in enumerate(way) if d != way[0]), len(way))
            if slowly or ((*s["at"], s["layer"]), way[0]) in slips:
                slowly, n = max(slowly - 1, 0), 1
            if way[0] > 7:
                got = minigames.ride(self, (*s["at"], s["layer"]), self.over[0]) if way[0] == 24 else \
                    (self.climb if way[0] > 15 else self.jump)(way[0] % 8)
                if got is None:
                    return None
                if not got:
                    self._blocked(s, way[0] % 8)
                continue
            n = minigames.gust(self, s, self.over[:n])
            to = self.over[n - 1]
            if self.run(way[0], n) is None:
                return None
            now = self.state()
            if now["map"] == s["map"]:
                here = *now["at"], now["layer"]
                self.trod |= {(s["map"], s["section"], *c) for c in [here, (*s["at"], s["layer"])] + self.over[:n] * (here == to)}
            if now["map"] == s["map"] and here != to:
                # a ledge or something else the codes don't show; the game slides along it, or up a bridge instead of
                # under it. Find the very step and remember it
                if n == 1:
                    self._blocked(s, way[0])
                else:
                    slowly = n
                    slips.add(((*s["at"], s["layer"]), way[0]))      # it may slide off somewhere else and come back here
        return False

    def wade(self, *goals):
        """go(), where something throws the party back that is not on the map, as beams of light do: each time, remember where
        that was and look for a way round. None when something else began, or on another map."""
        s = self.state()
        here = s["map"], s["section"]
        for _ in range(80):
            got = self.go(*goals)
            if got is not None:
                return got
            for _ in range(60):
                s = self.state()
                if s["free"] or (s["map"], s["section"]) != here:
                    break
                self.step(10)
            if (s["map"], s["section"]) != here or not s["free"]:
                return None
            self._blocked(s, self.ran)
        return False

    def leave(self, *to, door=None):
        """Walk out through an exit: the map number it leads to, and the section if that matters. `door`: this very exit."""
        s = self.state()
        ways = [door] if door else [e for e in self.exits() if (e["to"], e["section"])[:len(to)] == to]
        got = self.go(*([c for e in ways for c in self.doors(e["cells"], e["floor"])] or [c for e in ways for c in e["cells"]]))
        for _ in range(12 if got is False else 120):
            now = self.state()
            if (now["map"], now["section"]) != (s["map"], s["section"]) and now["mode"] != "loading":
                return True
            self.step(10)
        return False if got is False else None

    def warp(self, to, section, x, z, facing=0):
        """Go to any map at once, as a script would send the party there. For looking at places far ahead in the story: what
        happens there depends on the story, which this doesn't change."""
        self.write(GOING_TO, struct.pack("<HhhBB", to, int(x * 256), int(z * 256), section, facing))
        self.write(FIELD_STATE, b"\4")

    def face(self, way):
        """Turn round without taking a step."""
        for _ in range(3):
            if self.u8(OBJECTS + self.u8(LEADER) * 0xFC + 0x4C) == way:
                return True
            self.step(4, *self.arrows(way))
            self.step(12)
        return False

    def use(self, cell, way):
        """Stand on a cell, face one of the WAYS and press CROSS: books, chests, levers. True when something came of it."""
        if self.go(cell) and self.face(way):
            self.tap("CROSS", 4, 40)
        return not self.state()["free"]

    def party(self):
        """Who is in the party: 0 Ryu, 1 Nina, 2 Cray, 3 Scias, 4 Ursula, 5 Ershin, 6 Fou-Lu."""
        return [who for who in self.read(PARTY, 6) if who != 0xFF]

    def bring(self, who, *stay):
        """In the menu: move this one up from the back row, for the last one in front who is not Ryu and need not stay."""
        order = list(self.read(ORDER, 6))
        out = next((i for i in (2, 1, 0) if order[i] not in (0, 0xFF, *stay)), None)
        if who not in order[3:] or out is None:
            return who in order[:3]
        row = order.index(who) - 3
        self.tap("SQUARE", 4, 360)
        for button, wait in (*[("DOWN", 20)] * 4, ("CROSS", 90), ("CROSS", 60), ("RIGHT", 40), *[("DOWN", 40)] * row, ("CROSS", 60), ("LEFT", 40),
                             *[("DOWN" if out > row else "UP", 40)] * abs(out - row), ("CROSS", 90), *[("TRIANGLE", 90)] * 3):
            self.tap(button, 4, wait)
        for _ in range(20):
            if self.state()["free"]:
                break
            self.step(20)
        return who in self.read(ORDER, 3)

    def wear(self, who, weapon):
        """In the menu: put this weapon from the bag on one of the front row. True when it is worn."""
        order, worn = list(self.read(ORDER, 3)), lambda: self.u8(SAVED + who * 0x98 + 0x80)
        if who not in order or worn() == weapon:
            return worn() == weapon
        self.tap("SQUARE", 4, 360)
        for button, wait in *[("DOWN", 20)] * 2, ("CROSS", 90), ("CROSS", 90), *[("DOWN", 40)] * order.index(who), ("CROSS", 90):
            self.tap(button, 4, wait)
        for n in range(12):                  # the list has only what they can carry, so try one after the other
            self.tap("CROSS", 4, 60)
            for _ in range(n):
                self.tap("DOWN", 4, 30)
            self.tap("CROSS", 4, 90)
            if worn() == weapon:
                break
        for _ in range(8):
            if self.state()["free"]:
                break
            self.tap("TRIANGLE", 4, 90)
        return worn() == weapon

    def lead(self, who):
        """Let this one go first. False when nobody can change places here."""
        for _ in range(5):
            if self.u8(OBJECTS + self.u8(LEADER) * 0xFC + 0xC0) == who:
                return True
            self.tap("R2", 4, 40)
        return False

    def skill(self, cell, way, who):
        """Stand on a cell, face one of the WAYS and have this one use the skill they have outside battle."""
        if self.go(cell) and self.lead(who) and self.go(cell) and self.face(way):
            self.step(8)
            self.tap("TRIANGLE", 4, 60)
        return not self.state()["free"]

    def shove(self, cell, way):
        """Cray's skill with the button held: he only takes hold with the first press, and pushes for as long as it is down.
        True when what he pushed has moved."""
        if not (self.go(cell) and self.lead(2) and self.go(cell) and self.face(way)):
            return False
        self.step(8, "TRIANGLE")
        self.step(30, "TRIANGLE")
        at = self.state()
        for _ in range(12):
            self.step(10, "TRIANGLE")
            now = self.state()
            if now["free"]:
                break
        self.step(60)
        now = self.state()
        return (now["x"], now["z"]) != (at["x"], at["z"]) or now["at"] != tuple(cell[:2])

    def talk(self, slot):
        """Walk up to someone and talk. True when something came of it."""
        vain = []                            # where nobody could be talked to from, as when there is a ledge in between
        left = 0
        for _ in range(8):
            p = next((p for p in self.people() if p["kind"] == "person" and p["slot"] == slot), None)
            if not p:
                return False
            at, high = (round(p["x"]), round(p["z"])), self.heights()
            for far, ways in (1, WAYS[::2]), (2, WAYS[::2]), (1, WAYS[1::2]):      # 2: over a counter; the last: on a slanting bridge
                beside = [(at[0] - far * dx, at[1] - far * dz) for dx, dz in ways]
                floors = {p["layer"]} if any((*c, p["layer"]) in high for c in beside) else {c[2] for c in high}
                beside = [(*c, n) for c in beside for n in floors if n == p["layer"] or abs(high.get((*c, n), 999) - p["h"]) < 1.5]
                got = self.go(*(c for c in beside if vain.count((at, c[:2])) < 2))
                if got is not False:
                    break
            if got is None:
                return True
            if not got:
                return False
            s = self.state()
            way = ((at[0] - int(s["x"])) / far, (at[1] - int(s["z"])) / far)
            if way not in WAYS:              # they walked off meanwhile
                left += 1
                got = self.meet(slot) if left == 3 else None
                if got is not None:
                    return got
                continue
            self.face(WAYS.index(way))
            self.tap("CROSS", 4, 40)
            if not self.state()["free"]:
                return True
            vain.append((at, s["at"]))
        return False

    def meet(self, slot, side=3):
        """Someone who runs as fast as the party can and turns back when it is within two cells of the point two cells
        ahead. So watch which way they go round, stand to the side of it, and dash in as they pass: whoever is farther
        ahead of them than to the side is seen, whoever is not comes up right behind them. None for those who only stroll."""
        def where():
            p = next((p for p in self.people() if p["kind"] == "person" and p["slot"] == slot), None)
            return p and (p["x"], p["z"], p["layer"])
        track, was, fast = {}, where(), 0
        for i in range(800):
            self.step(4)
            now = where()
            if not now or not self.state()["free"]:
                return False
            dx, dz = now[0] - was[0], now[1] - was[1]
            if dx or dz:                     # which way they run, by the cell
                track[int(now[0] + 0.5), int(now[1] + 0.5), now[2]] = 2 if dx else 4
            fast = max(fast, abs(dx) + abs(dz))
            if i == 40 and fast < 0.4:
                return None
            was = now
        s, (came, _) = self.state(), self._search()
        shut, walls, spots = set(), self.walls[self._ground[0]], []
        for (x, z, layer), way in track.items():
            ix, iz = WAYS[way]
            if any(track.get((x + i * ix, z + i * iz, layer)) != way for i in range(-3, 4)):
                continue                     # not straight here
            for d in (way + 2) % 8, (way + 6) % 8:           # the way in
                cells = [(x - i * WAYS[d][0], z - i * WAYS[d][1], layer) for i in range(side, -1, -1)]
                if cells[0] in came and all((n, d) in self._ground[1].steps(c, (), shut, walls) for c, n in zip(cells, cells[1:])):
                    spots.append((abs(cells[0][0] - s["at"][0]) + abs(cells[0][1] - s["at"][1]), cells[0], (x, z), d))
        for _, c, (x, z), d in sorted(spots)[::5][:4]:
            if not self.go(c):
                continue
            self.face(d)
            was = where()
            for _ in range(2000):
                now = where()
                if not now:
                    return False
                away, closer = abs(now[0] - x) + abs(now[1] - z), abs(now[0] - x) + abs(now[1] - z) < abs(was[0] - x) + abs(was[1] - z)
                if closer and away <= side + 0.5:
                    break
                was = now
                self.step(2 if away < 8 else 8)
            for i in range(20):
                self.step(2, *self.arrows(d), self.button(4), *["CROSS"] * (i > 4 and i % 2))
                if not self.state()["free"]:
                    return True
        return False

    # --- starting, camping, saving ------------------------------------------------------------
    def title(self):
        """From power-on to the title menu."""
        self.step(max(1, 1800 - self.frame))
        self.tap("START", 4, 300)            # out of the opening movie
        self.tap("START", 4, 90)
        self.tap("DOWN", 4, 30)              # to OPTION: with a save on the card the cursor starts on LOAD GAME

    def new_game(self):
        """From power-on to the first moment the player can walk."""
        self.title()
        self.tap("LEFT", 4, 30)
        self.tap("CROSS", 4, 120)
        return self.play_on(40000)

    def load_game(self, file=1):
        """From power-on: load this file from memory card 1."""
        self.title()
        self.tap("RIGHT", 4, 30)
        self.tap("CROSS", 4, 170)
        self.tap("CROSS", 4, 170)            # memory card 1
        self._pick(file)
        self.tap("CROSS", 4, 60)
        self.tap("CROSS", 4, 60)
        return self.play_on(2000)

    def _pick(self, file):
        for button, times in ("RIGHT", (file - 1) % 3), ("DOWN", (file - 1) // 3):       # three in a row
            for _ in range(times):
                self.tap(button, 4, 12)

    def camp(self):
        """Pitch the tent on the world map and go inside."""
        self.tap("!SQUARE" if self.pad else "TRIANGLE", 4, 60)            # the only place where the Japanese game has the button that runs for it
        self.tap("CROSS", 4, 60)
        self.play_on(2000)
        return self.leave(0x21E) and self.play_on(1500)

    def save_game(self, file=1):
        """At the book in the tent: save to this file on memory card 1. True when the card has changed."""
        card = self.work / "cards" / "card1.mcd"
        before = card.read_bytes() if card.exists() else b""
        if not self.use((4, 2), 0):
            return False
        self.tap("DOWN", 4, 20)
        self.tap("CROSS", 4, 230)
        self.tap("CROSS", 4, 170)            # memory card 1
        self._pick(file)
        self.tap("CROSS", 4, 60)
        self.tap("CROSS", 4, 60)             # yes
        for _ in range(20):
            self.step(60)
            if self.state()["mode"] == "field":
                break
            self.tap("CROSS", 4, 4)
        return self.play_on(600) and card.read_bytes() != before

    # --- the world map ------------------------------------------------------------------------
    def places(self):
        """The places on the world map: {number: name, position, and the place each arrow leads to}."""
        out, names = {}, (Path(__file__).parent / "places.txt").read_text(encoding="utf-8").split("\n") if self.pad else None     # the American names, by number
        for i in range(108):
            r = self.read(NODES + 20 * i, 20)
            if r[0] == 255:
                break
            at = 0x80010000 + self.u16(0x80010000 + 2 * struct.unpack_from("<H", r, 14)[0])
            name = names[i] if names else "".join(chr(c) for c in self.read(at, 24).split(b"\0")[0] if 32 <= c < 127)
            out[i] = dict(name=name, x=r[0], z=r[1], to={d: n for d, n in zip(("UP", "DOWN", "RIGHT", "LEFT"), r[8:12]) if n != 255})
        return out

    def place(self):
        return (self.u32(NODE) - self.there(NODES)) // 20

    def travel(self, to):
        """Go to a place on the world map, by name. True there, None when a scene or a fight began."""
        places, start = self.places(), self.place()
        came, queue = {start: None}, deque([start])
        while queue and places[queue[0]]["name"] != to:
            at = queue.popleft()
            for d, n in places[at]["to"].items():
                if n not in came and n in places:
                    came[n] = at, d
                    queue.append(n)
        if not queue:
            return False
        way, at = [], queue[0]
        while came[at]:
            way.insert(0, (came[at][1], at))
            at = came[at][0]
        for arrow, n in way:
            there = self.road(arrow, n)
            if there is not True:
                return there
        return True

    def road(self, arrow, to, meet=False):
        """Follow a road on the world map. True there, False when it is closed, None when something began. On the way a
        mark can appear over the leader's head: CROSS within half a second says yes to it. That is only done for one that
        stays, which the story put there, or with meet, which makes one appear."""
        there, still, s = (self.places()[to]["x"], self.places()[to]["z"]), 0, self.state()
        start = s["x"], s["z"]
        for i in range(1200):
            was = self.state()
            if was["map"] != WORLD or was["mode"] != "field" or was["field"]:
                return None
            if (was["x"], was["z"]) == there:
                self.step(20)
                return True
            if self.peace and not meet or meet and i == 10:
                self.write(STEPS_LEFT, b"\3" if meet else b"\x40")
            self.step(2, arrow)
            now = self.state()
            still = still + 1 if (now["x"], now["z"]) == (was["x"], was["z"]) else 0
            if still % 40 == (4 if meet else 39) and (now["x"], now["z"]) != start:
                self.step(4)
                self.tap("CROSS", 4, 30)
            if still > 90:
                return False
        return False

    def enter(self):
        """Go into the place the party stands at."""
        self.tap("CROSS", 4, 30)
        for _ in range(60):
            if self.u16(MAP) != WORLD and self.state()["mode"] != "loading":
                return True
            self.step(10)
        return False

    # --- scenes and battles -------------------------------------------------------------------
    def play_on(self, frames=20000):
        """Get through text, scenes and battles until the player can walk. What was said is kept in `said`."""
        chain = [self.state()["map"], self.state()["section"]]
        try:
            return self._play_on(frames, chain)
        finally:
            self._learn(chain)

    def _answer(self, options, chain):
        """The next answer to try. One question may lead to another, so every chain of answers is followed to its end."""
        count, done = self.talks.setdefault((*chain, str(options)), (len(options), set()))
        i = next((i for i in range(count) if i not in done), self.answer % count)
        chain += [str(options), i]
        return i, done

    def _learn(self, chain):
        """This chain of answers is at its end; and a question with nothing left to try ends the one before it, too."""
        self.quiz, deep = 0, len(chain) > 4
        while len(chain) > 2:
            *chain, i = chain
            count, done = self.talks[tuple(chain)]
            done.add(i)
            if len(done) < count:
                self.quiz = 2 if deep else 1
                break
            chain = chain[:-1]

    def _play_on(self, frames, chain):
        end, calm, again, came = self.frame + frames, 0, {}, (None, self.frame)
        while self.frame < end:
            s = self.state()
            if minigames.mast.on(self):
                s["free"] = s["menu"] = False                          # up there nobody walks about, and there is no compass
            if (s["map"], s["section"]) != came[0]:
                came = (s["map"], s["section"]), self.frame
            if minigames.sea(self):
                continue
            calm = calm + 1 if s["free"] else 0
            if calm > 3:
                if minigames.walk(self):
                    calm = 0
                    continue
                return True
            if s["free"]:
                self.step(4)
            elif s["map"] == WORLD and s["mode"] == "field" and not s["field"]:
                self.step(30)                # no button here: CROSS would go back in
                now = self.state()
                if now["map"] == WORLD and (s["x"], s["z"]) == (now["x"], now["z"]):
                    return True
            elif tower.stair(self):
                continue
            elif s["mode"] == "battle":
                self.fight()
                end = max(end, self.frame + 3000)
            elif s["menu"] and s["map"] == TENT and self.rested != self.story():     # Rest is the first line of the camp's menu: once for every step of the story
                self.rested = self.story()
                self.tap("CROSS", 4, 60)
            elif s["menu"] or s["mode"] == "menu":
                self.tap("TRIANGLE", 4, 20)
            elif s["mode"] in ("shop", "inn", "manillo"):    # an inn ends at the save screen
                self.tap("TRIANGLE", 4, 20)
            elif s["mode"] == "message" and (asked := self.choice()):
                options = asked[0]
                if str(options) in again:    # asked again: the next answer, or it never ends
                    i, done = again[str(options)]
                    done.add(i)
                    i = (i + 1) % len(options)
                elif s["map"] == RUIN and not self.wish and (no := [o for o in options if "wrong" in o or "I don't know" in o]):
                    i, done = options.index(no[-1]), set()      # Fou-Lu asks whether people deserve any better: no is the good ending
                elif self.wish in options:
                    i, done = options.index(self.wish), set()
                else:
                    i, done = self._answer(options, chain)
                again[str(options)] = i, done
                self.asked.append((options, options[i]))
                self.reply(i)
            elif s["mode"] == "message":
                text = self.text()
                if text and not (self.said or [""])[-1].endswith(text):      # not the rest of the same text
                    self.said.append(text)
                self.tap("CROSS", 3, 9)
            elif done := minigames.play(self):
                end = max(end, self.frame + frames) if done == "on" else end
            elif s["mode"] == "field" and self.frame < came[1] + 90:
                self.step(5)                 # just come in: CROSS would open the door behind them
            else:
                self.tap("CROSS", 3, 9)      # some scenes in the field wait for it too
        return False

    def enemies(self):
        """The enemies in this battle: slot, name, HP now and at most."""
        rows = []
        for i in range(6):
            e = self.read(ENEMIES + i * 0x1C8, 0x100)
            if e[0] & 1:
                rows.append(dict(slot=i, name=e[0x9C:0xA4].split(b"\0")[0].decode("latin-1"), down=e[0xAF] >> 7,
                                 hp=struct.unpack_from("<I", e, 0xB0)[0], max=struct.unpack_from("<I", e, 0xD4)[0]))
        return rows

    cheat = False       # weak enemies and a full party: for getting through the story, not for testing fights

    def heal(self):
        """Everyone full, in the characters' records and in the battle's own copies."""
        rows = [(SAVED + i * 0x98 + 0x14, SAVED + i * 0x98 + 0x38) for i in range(7)]
        if self.state()["mode"] == "battle":
            rows += [(FIGHTERS + i * 0x1A4 + 0xB0, FIGHTERS + i * 0x1A4 + 0xD4) for i in range(6) if self.u8(FIGHTERS + i * 0x1A4) & 1]
        for now, most in rows:
            full = self.read(most, 8)
            if 0 < struct.unpack_from("<I", full)[0] <= 9999 and self.read(now, 8) != full:
                self.write(now, full)

    def weaken(self):
        """Leave ordinary enemies one hit from defeat and too slow to parry it. The invincible ones are left alone: the
        story decides about them."""
        real = 1000000 if self.u16(MAP) == RUIN else 60000          # the last fights are won, however strong they are
        for e in self.enemies():
            at = ENEMIES + e["slot"] * 0x1C8
            if not e["down"] and 1 < e["hp"] <= e["max"] < real:
                self.write(at + 0xB0, struct.pack("<I", 1))
            if not e["down"] and e["max"] < real:
                for agility in 0xE2, 0x102:
                    self.write(at + agility, struct.pack("<H", 1))
            if e["max"] >= 1000000:              # Fou-Lu by himself: his blows are meant for a party that did not skip its fights
                for i in range(6):
                    self.write(FIGHTERS + i * 0x1A4 + 0xD4, struct.pack("<I", 9999))
        self.heal()

    def proof(self):
        """Blades and shots do nothing to those left. A dragon helps: Yuna's four guards take no harm at all until Fou-Lu is one,
        and one of the two guardians in the First Emperor's Tomb is only hurt by magic and dragons."""
        left = [e for e in self.enemies() if not e["down"]]
        return left and all(self.read(ENEMIES + e["slot"] * 0x1C8 + 0xE6, 2) == b"\7" * 2 for e in left)

    def fight(self, frames=30000):
        """Everyone attacks until the battle is over."""
        end, turn, dragon, asked, guard = self.frame + frames, 0, False, False, False
        while self.frame < end:
            if self.state()["mode"] != "battle":
                return True
            asks = self.choice()
            if asks and any("wrong" in o for o in asks[0]):     # Fou-Lu asks in the middle of the last fight: agreeing ends the world
                self.asked.append((asks[0], next(o for o in asks[0] if "wrong" in o)))
                self.reply(asks[0].index(self.asked[-1][1]))
                end, turn = self.frame + frames, 0
                continue
            if self.u8(BATTLE) != 1:                            # 1: the commands are open
                asked = False
            elif not asked and any(e["max"] >= 1000000 for e in self.enemies()):     # Fou-Lu: Ryu can only hold out
                asked = True
                if not guard:                                   # the menu remembers it for the next turns
                    guard = True
                    self.step(30)
                    self.tap("UP", 3, 15)                       # Guard
            elif not asked and self.proof():                    # the first of the party turns into a dragon, then breathes at them
                asked = True
                self.step(60)
                self.tap("DOWN", 3, 15)                         # Special
                for wait in (25, 30) if dragon else (25, 30, 30):       # the breath is on top; before that Meditate, first dragon
                    self.tap("CROSS", 3, wait)
                dragon = True
            if self.cheat and turn % 8 == 0 and turn < 1200:        # a fight that will not end may be one to lose
                self.weaken()
            turn += 1
            self.tap("CROSS", 3, 7)
        raise Stuck(f"battle not over after {frames} frames: {self.enemies()}")
