"""The Archipelago client in the running game, against tools/test/ap/room.py on 127.0.0.1.

    python tools/test/ap/ap_test.py GAME.exe DISC.cue WORK [scenario ...] [--port 38290]

The build needs the debug server (docs/BUILDING.md). WORK is a folder of the robot's (tools/robot) with these saved moments in
states/: `two` (Kasq Woods: chest 137 and hiding place 15), `chest` (the wreck at sea: chest 95), `foulu` (Fou-Lu and chest 113), `battle`
(choosing commands) and `world` (Ryu's party on the world map). Hidden and silent, one game at a time. Every scenario is a new room; all run when none is
named."""
from __future__ import annotations

import argparse
import base64
import ctypes
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(HERE.parents[1] / "robot")]
from bof4 import Stuck, Game as Robot  # noqa: E402

CHEST, HIDDEN, KEY = 0x1000, 0x2000, 0x4000
BLOCK, CHESTS, SPOTS, KEYS, ZENNY, BAG, NAME = 0x8011B6E8, 0x8011B63C, 0x8011B65C, 0x8011B598, 0x8011AD80, 0x8011AD98, 0x8001DF00
INSURANCE = 0x8011B6BC
PEOPLE, PARTY, ENEMIES = 0x801172B0, 0x801C79B8, 0x801C6EC0
A: argparse.Namespace
FAILED: list[str] = []
STARTED: list[subprocess.Popen] = []


def check(what: str, ok: object, detail: object = "") -> None:
    print(f"  {'PASS' if ok else 'FAIL'} {what}{f' ({detail})' if detail != '' and not ok else ''}", flush=True)
    if not ok:
        FAILED.append(what)


class Room:
    def __init__(self, *args: str, port: int = 0) -> None:
        self.dir = Path(A.work) / "ap" / f"room{port}"
        shutil.rmtree(self.dir, ignore_errors=True)
        self.proc = subprocess.Popen([sys.executable, "-B", str(HERE / "room.py"), "--port", str(A.port + port), "--dir", str(self.dir), *args],
                                     creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        STARTED.append(self.proc)
        if not self.wait("listening"):
            raise RuntimeError("the test room did not start")

    def log(self) -> list[str]:
        try:
            return (self.dir / "room.log").read_text(encoding="utf-8").splitlines()
        except OSError:
            return []

    def has(self, text: str) -> bool:
        return any(text in line for line in self.log())

    def wait(self, text: str, n: int = 1, seconds: float = 10) -> bool:
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if sum(text in line for line in self.log()) >= n:
                return True
            time.sleep(0.05)
        return False

    def order(self, *lines: str) -> None:
        tmp, cmd = self.dir / "room.tmp", self.dir / "room.cmd"
        tmp.write_text("\n".join(lines), encoding="utf-8")
        while cmd.exists():
            time.sleep(0.02)
        tmp.rename(cmd)
        while cmd.exists():
            time.sleep(0.02)
        time.sleep(0.2)

    def stop(self) -> None:
        self.proc.kill()
        self.proc.wait()


def encrypted(text: str) -> str:
    """What the launcher writes: base64 of the text encrypted for this Windows user."""
    class Blob(ctypes.Structure):
        _fields_ = [("n", ctypes.c_uint32), ("p", ctypes.POINTER(ctypes.c_char))]
    a, b = Blob(len(text), ctypes.create_string_buffer(text.encode())), Blob()
    ctypes.windll.crypt32.CryptProtectData(ctypes.byref(a), None, None, None, None, 1, ctypes.byref(b))
    return base64.b64encode(ctypes.string_at(b.p, b.n)).decode()


class Game(Robot):
    words = ""

    def __init__(self, state: str | None, slot: str = "Ryu", deathlink: bool = False, password: str = "", port: int = 0, on: bool = True, work: str = "") -> None:
        data = Path(work or A.work) / "data"
        data.mkdir(parents=True, exist_ok=True)
        (data / "bof4.ini").write_text(f"[archipelago]\nenabled = {str(on).lower()}\nserver = 127.0.0.1:{A.port + port}\nslot = {slot}\n"
                                       f"deathlink = {str(deathlink).lower()}\n", newline="\n")
        key = data / "archipelago.key"
        key.write_text(encrypted(password) + "\n") if password else key.unlink(missing_ok=True)
        super().__init__(A.exe, A.disc, work or A.work, state)
        STARTED.append(self.process)
        self.peace = state != "battle"
        if state:
            self.write(CHESTS, bytes(32))
            self.write(SPOTS, bytes(8))                      # nothing found yet
            if state != "battle":
                self.step(60)

    def written(self) -> str:
        self.log.flush()
        return (self.work / "game.log").read_text(encoding="utf-8", errors="replace")

    def soon(self, test, seconds: float = 12) -> bool:
        """The network needs real time, the game frames."""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if test():
                return True
            self.step(10)
            time.sleep(0.02)
        return False

    def told(self, text: str, n: int = 1, seconds: float = 12) -> bool:
        return self.soon(lambda: sum(text in line for line in self.written().splitlines() if line.startswith("[ap]")) >= n, seconds)

    def w32(self, at: int, value: int) -> None:
        self.write(at, value.to_bytes(4, "little"))

    def bag(self, item: int, other: bool = False) -> int:
        row = self.read(BAG + 0x200 * (item >> 8) + 0x100 * other, 0x100)
        return sum(row[i + 1] for i in range(0, 0x100, 2) if row[i] == item & 0xFF)

    def bags(self) -> bytes:
        return bytes(self.read(BAG, 0x800))

    def taken(self) -> int:
        return self.u16(BLOCK + 2)

    def keys(self, other: bool = False) -> list[int]:
        return [i for i in self.read(KEYS + 24 * other, 24) if i]

    def found(self, place: int) -> bool:
        return bool(self.u8((SPOTS if place >= HIDDEN else CHESTS) + (place & 0xFF) // 8) >> place % 8 & 1)

    def open(self, place: int) -> bool:
        """Opens a chest of this map, or looks into a hiding place of it."""
        if place < HIDDEN:
            slot = next((i for i in range(32) if self.u8(PEOPLE + 200 * i) & 1 and self.read(PEOPLE + 200 * i + 1, 1)[0] == 9 and self.u8(PEOPLE + 200 * i + 8) == place & 0xFF), None)
            if slot is None:
                return False
            self.talk(slot)
            self.step(60)
            self.shot(f"ap_{place & 0xFF}")
            self.words = bytes(self.read(NAME, 21)).split(b"\0")[0].decode("latin1")
        else:
            for _cell, side, way in self.sights():
                try:
                    self.use(side, way)
                except Stuck:
                    continue
                if self.found(place):
                    break
            self.step(60)
            self.tap("CROSS", 4, 60)
            self.words = bytes(self.read(NAME, 21)).split(b"\0")[0].decode("latin1")
        self.play_on(900)
        return self.found(place)


def items() -> None:
    """Own item, somebody else's, money, a full bag, an older state, a lost connection, a hint."""
    room = Room("--place", f"{CHEST | 137}=0x{0x400 + 600 // 20:X}", f"{HIDDEN | 15}=901@2")
    with Game("two") as g:
        check("connects", room.wait("connect Ryu ok") and g.told("connected as Ryu"))
        purse, start = g.u32(ZENNY), g.taken()
        had, insured = g.bags(), g.read(INSURANCE, 40)
        check("a chest opens", g.open(CHEST | 137))
        check("it names what lies there", g.words == "600 Zenny", g.words)
        g.shot("ap_chest")
        check("the place is told", g.soon(lambda: room.has(f"Ryu check {CHEST | 137} item {0x41E} for Ryu")))
        check("the money comes once, from the server", g.soon(lambda: g.taken() == start + 1) and g.u32(ZENNY) == purse + 600, g.u32(ZENNY) - purse)
        check("another player's item: opens", g.open(HIDDEN | 15))
        check("a short name", g.words.startswith("Pr") and len(g.words) <= 20, g.words)
        check("told, and said in full", g.told("Sent Progressive Sword Upgrade to Pal") and room.wait(f"Ryu check {HIDDEN | 15} item 901 for Pal"))
        check("nothing goes into the bag", g.bags() == had and g.taken() == start + 1)

        vitamin, sword, ring = g.bag(2), g.bag(0x105), g.bag(0x303)
        room.order("send 0x2002", "send 0x105", "send 0x303", "send 0x40A")
        check("four from Pal: three Vitamins, a sword, a ring, money", g.soon(lambda: g.taken() == start + 5) and (g.bag(2), g.bag(0x105), g.bag(0x303)) == (vitamin + 3, sword + 1, ring + 1)
              and g.u32(ZENNY) == purse + 800, (g.taken(), g.bag(2), g.bag(0x105), g.bag(0x303), g.u32(ZENNY) - purse))
        check("with the names", g.told("Got Vitamin x3 from Pal") and g.told("Got Short Sword from Pal") and g.told("Got 200 Zenny from Pal"), g.written()[-300:])

        row = bytes(g.read(BAG + 0x400, 0x100))
        g.write(BAG + 0x400, b"\1\1" * 0x80)
        room.order("send 0x202")
        check("a full bag waits", g.told("Your bag is full. Make room for") and g.taken() == start + 5)
        g.step(400)
        check("and says it once", g.written().count("bag is full") == 1)
        g.write(BAG + 0x400, row)
        room.order("send 0x105")
        check("then it comes, and what came after it", g.soon(lambda: g.taken() == start + 7) and g.bag(0x105) == sword + 2 and g.bag(0x202), (g.taken(), g.bag(0x105), g.bag(0x202)))

        g.save("ap-test")
        room.order("send 2", "send 2")
        check("two more", g.soon(lambda: g.taken() == start + 9) and g.bag(2) == vitamin + 5)
        g.load("ap-test")
        check("an older state gets them again, once", g.taken() == start + 7 and g.soon(lambda: g.taken() == start + 9) and g.bag(2) == vitamin + 5, (g.taken(), g.bag(2)))

        room.order("drop")
        check("a lost connection is said", g.told("connection lost"))
        check("and comes back", g.told("connected as Ryu", 2, 30))
        room.order(f"hint {CHEST | 9}")
        check("a hint names item and place", g.told("Hint: your"), g.written()[-200:])
        check("the insurance next to our bytes is as it was", g.read(INSURANCE, 40) == insured)
        check("nothing went wrong meanwhile", "dispatch miss" not in g.written().lower())
    room.stop()


def away() -> None:
    """A chest, opened while the server is away."""
    room = Room("--place", f"{CHEST | 95}=0x105")
    with Game("chest") as g:
        g.told("connected as Ryu")
        sword = g.bag(0x105)
        room.order("close")
        g.told("connection lost")
        check("a chest opens without a server", g.open(CHEST | 95) and not room.has(f"check {CHEST | 95} "))
        check("it names what lies there", g.words == "Short Sword", g.words)
        g.step(300)
        check("and gives nothing yet", g.bag(0x105) == sword)
        room.order("open")
        check("it is told when the server is back", g.soon(lambda: room.has(f"check {CHEST | 95} "), 45))
        check("and its item comes", g.soon(lambda: g.bag(0x105) == sword + 1), g.taken())
        check("nobody is told that it was sent", "to Ryu" not in g.written())
    room.stop()


def foulu() -> None:
    """Fou-Lu keeps what he finds for himself; what comes from others goes to Ryu's bag, and so do story items."""
    room = Room("--place", f"{CHEST | 113}=0x105")
    with Game("foulu") as g:
        g.told("connected as Ryu")
        mine, theirs = g.bag(0x105), g.bag(0x105, True)
        check("he opens a chest", g.open(CHEST | 113) and g.words == "Short Sword", g.words)
        check("his own find is his", g.soon(lambda: g.bag(0x105) == mine + 1) and g.bag(0x105, True) == theirs, (g.bag(0x105), g.bag(0x105, True)))
        purse, other = g.u32(ZENNY), g.u32(ZENNY + 4)
        room.order("send 0x105", "send 0x40A", "send 0x603")
        check("the rest is Ryu's", g.soon(lambda: g.taken() == 4) and g.bag(0x105, True) == theirs + 1 and g.bag(0x105) == mine + 1
              and (g.u32(ZENNY), g.u32(ZENNY + 4)) == (purse, other + 200) and 43 in g.keys(True) and 43 not in g.keys(), (g.taken(), g.keys(True), g.keys()))
    room.stop()


def saves() -> None:
    """What was taken is in the save itself: after a restart only the rest comes. A new game starts from the first item."""
    room = Room()
    for card in (Path(A.work) / "cards").glob("*.mcd"):
        card.unlink()                                        # an earlier test's save would be asked about first
    with Game("world") as g:
        g.told("connected as Ryu")
        room.order("send 2", "send 3")
        check("two items before saving", g.soon(lambda: g.taken() == 2), g.taken())
        had = g.bag(2), g.bag(3), g.bag(0x202)
        check("the game is saved", g.camp() and g.save_game(1))
        room.order("send 0x202")
        check("one after it", g.soon(lambda: g.taken() == 3))
    with Game(None) as g:
        g.load_game(1)
        check("the save remembers", g.soon(lambda: g.taken() == 3) and (g.bag(2), g.bag(3), g.bag(0x202)) == (had[0], had[1], had[2] + 1), (g.taken(), g.bag(2), g.bag(3), g.bag(0x202), had))
    with Game(None) as g:
        g.new_game()
        check("a new game starts from the first item", g.soon(lambda: g.taken() == 3, 60) and g.bag(2) >= 1 and g.bag(0x202) == 1, g.taken())
    room.stop()


def off() -> None:
    """Off, everything is the game's own again."""
    with Game("chest", on=False) as g:
        had = g.bags()
        check("a chest gives its own thing", g.open(CHEST | 95) and g.bags() != had and g.words == "", g.words)
        check("and nothing is written into the save", g.u16(BLOCK) == 0)


def death() -> None:
    """A real loss is sent; one from outside ends the battle, now or in the next one."""
    room = Room("--death-link")

    def lost(g, fair: bool = False) -> bool:
        for _ in range(400):
            if g.u8(0x8011DED4) == 6 and g.u8(0x8011DED6) == 2:
                return True
            if fair and 1 <= g.u8(0x8011DED4) < 6:           # one blow is enough for each of them, no blow is for the enemies
                for i in range(6):
                    if g.u8(ENEMIES + 0x1C8 * i) & 1:
                        g.w32(ENEMIES + 0x1C8 * i + 0xB0, g.u32(ENEMIES + 0x1C8 * i + 0xD4))
                    if g.u8(PARTY + 0x1A4 * i) & 1 and g.u32(PARTY + 0x1A4 * i + 0xB0) > 1:
                        g.w32(PARTY + 0x1A4 * i + 0xB0, 1)
            g.tap("CROSS", 3, 27)
        return False
    with Game("battle") as g:
        check("the room's own choice counts", g.told("DeathLink is on") and room.wait("tags", 1, 10))
        room.order("death hit a mine")
        check("a death from outside is said", g.told("your party falls at the end of this turn"), g.written()[-300:])
        check("the battle is lost", lost(g), g.read(0x8011DED4, 8).hex())
        g.step(300)
        check("and nothing is sent back", not room.has("bounce"))
        g.load("two")                                        # out of the lost battle
        g.step(30)
        g.load("battle")
        g.step(30)
        check("a real loss is told", lost(g, True) and g.soon(lambda: room.has("bounce DeathLink"), 20) and room.has("Ryu's party fell in battle"))
        g.step(300)
        check("and it is sent once", sum("bounce DeathLink" in line for line in room.log()) == 1)
    room.stop()


def refused() -> None:
    """Wrong password, wrong name, no server: said in plain words, and the game can be played."""
    room = Room("--password", "kipw")
    with Game("two", password="wrong") as g:
        check("a wrong password", g.told("the password is wrong"))
    with Game("two", password="kipw") as g:
        check("the right one", g.told("connected as Ryu"))
        check("is never written to the log", "kipw" not in g.written())
    with Game("two", slot="Nobody", password="kipw") as g:
        check("a wrong name", g.told("nobody in this room is called Nobody"))
    room.stop()
    with Game("chest") as g:
        check("without a server the game plays", g.open(CHEST | 95) and g.words == "a thing", g.words)
        check("and the place is kept for later", g.found(CHEST | 95) and g.taken() == 0)


SCENARIOS = {f.__name__: f for f in (items, away, foulu, saves, off, death, refused)}


def arguments(doc: str, *more) -> argparse.Namespace:
    global A
    ap = argparse.ArgumentParser(description=doc, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("exe", "disc", "work"):
        ap.add_argument(name)
    for name, options in more:
        ap.add_argument(name, **options)
    ap.add_argument("--port", type=int, default=38290)
    A = ap.parse_args()
    A.exe, A.disc, A.work = (str(Path(p).resolve()) for p in (A.exe, A.disc, A.work))
    os.environ["PSX_X_STATE_ALLOW_PROFILE_MISMATCH"] = "1"
    return A


def finish() -> None:
    for p in STARTED:
        p.kill()
    print("FAILED: " + ", ".join(FAILED) if FAILED else "all passed")
    raise SystemExit(bool(FAILED))


def main() -> None:
    a = arguments(__doc__, ("scenarios", dict(nargs="*", choices=[[], *SCENARIOS])))
    for name in a.scenarios or SCENARIOS:
        print(name, flush=True)
        try:
            SCENARIOS[name]()
        except Exception as error:  # noqa: BLE001
            check(f"{name} runs to its end", False, repr(error))
        for p in STARTED:
            p.kill()
    finish()


if __name__ == "__main__":
    main()
