"""The client in two running games against the real Archipelago: a room its generator made, hosted by its server on 127.0.0.1.

    python tools/test/ap/real_room.py GAME.exe DISC.cue WORK STATE ARCHIPELAGO_FOLDER [--port 38290]

ARCHIPELAGO_FOLDER is a copy of an Archipelago install (0.6.8), never your own one: bof4.apworld goes into its custom_worlds and
the players' files into its Players folder. The room: "Ryu" (DeathLink on) and "Nina", both this game, and "Finder"
(ChecksFinder, played by this script). WORK is as in ap_test.py, and STATE a moment beside chest 137 and hiding place 15 (map 230).
Two games run at once, hidden and silent."""
from __future__ import annotations

import io
import json
import pickle
import re
import shutil
import subprocess
import sys
import time
import zipfile
import zlib
from pathlib import Path

from websockets.sync.client import connect

import ap_test as T
from ap_test import CHEST, CHESTS, HIDDEN, Game, check

BASE, PASSWORD = 0x0B4F0000, "kipw"
QUIET = getattr(subprocess, "CREATE_NO_WINDOW", 0)
PLAYERS = {"Ryu": "Breath of Fire IV:\n  death_link: true\n", "Nina": "Breath of Fire IV:\n  story_items: vanilla\n", "Finder": "ChecksFinder: {}\n"}
FIRST = [CHEST | 137, HIDDEN | 15]                  # both on the map of the state
LATER = CHEST | 95                                  # only marked as found in the save


class Plain(pickle.Unpickler):
    """The multidata holds Archipelago's own small classes; plain stand-ins are enough to read it, and run nothing."""
    def find_class(self, module: str, name: str):
        return type(name, (tuple,), {"__new__": lambda cls, *a: tuple.__new__(cls, a)})


def generate(ap: Path) -> Path:
    """A room from Archipelago's own generator."""
    subprocess.run([sys.executable, "-B", str(T.HERE.parents[1] / "apworld/build_apworld.py"), "--out", str(ap / "custom_worlds/bof4.apworld")], check=True)
    players, out = ap / "test-players", ap / "test-output"
    for folder in (players, out):
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir()
    for name, rows in PLAYERS.items():
        (players / f"{name}.yaml").write_text(f"name: {name}\ngame: {rows.split(':')[0]}\n{rows}", encoding="utf-8")
    log = subprocess.run([str(ap / "ArchipelagoGenerate.exe"), "--player_files_path", str(players), "--outputpath", str(out)], cwd=ap, stdin=subprocess.DEVNULL,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", creationflags=QUIET, timeout=300).stdout
    made = list(out.glob("AP_*.zip"))
    check("Archipelago makes the room", made, log[-1500:])
    return made[0]


class Server:
    def __init__(self, folder: Path, exe: Path, data: Path, port: int) -> None:
        self.args, self.path, self.n = (exe, data, port), folder / "server.txt", 0
        self.path.write_text("")
        self.start()

    def start(self) -> None:
        exe, data, port = self.args
        self.n += 1
        self.out = self.path.open("a")
        self.proc = subprocess.Popen([str(exe), "--host", "127.0.0.1", "--port", str(port), "--password", PASSWORD, str(data)], cwd=exe.parent, stdin=subprocess.PIPE,
                                     stdout=self.out, stderr=subprocess.STDOUT, text=True, creationflags=QUIET)
        T.STARTED.append(self.proc)
        if not self.wait("server listening", self.n, 40):
            raise RuntimeError("the server did not start: " + self.log()[-600:])

    def log(self) -> str:
        return self.path.read_text(encoding="utf-8", errors="replace")

    def wait(self, text: str, n: int = 1, seconds: float = 12) -> bool:
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if len(re.findall(text, self.log())) >= n:
                return True
            time.sleep(0.05)
        return False

    def say(self, line: str) -> None:
        self.proc.stdin.write(line + "\n")
        self.proc.stdin.flush()

    def stop(self) -> None:
        self.say("/exit")
        try:
            self.proc.wait(10)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()
        self.out.close()


class Finder:
    def __init__(self, port: int) -> None:
        self.ws = connect(f"ws://127.0.0.1:{port}", max_size=None)
        self.ws.recv(10)
        self.send(cmd="Connect", password=PASSWORD, game="ChecksFinder", name="Finder", uuid="finder", items_handling=7, slot_data=False,
                  tags=["DeathLink"], version={"major": 0, "minor": 6, "build": 8, "class": "Version"})
        for _ in range(9):
            for m in json.loads(self.ws.recv(10)):
                if m["cmd"] == "Connected":
                    self.places = m["missing_locations"] + m["checked_locations"]
                    return
        raise RuntimeError("Finder was not let in")

    def send(self, **m) -> None:
        self.ws.send(json.dumps([m]))


def play(folder: Path, room: Path, ap: Path) -> None:
    with zipfile.ZipFile(room) as z:
        data = folder / "room.archipelago"
        data.write_bytes(z.read(next(n for n in z.namelist() if n.endswith(".archipelago"))))
    multi = Plain(io.BytesIO(zlib.decompress(data.read_bytes()[1:]))).load()
    slots = {info[0]: slot for slot, info in multi["slot_info"].items()}
    who = {slot: name for name, slot in slots.items()}
    places = {name: multi["locations"][slot] for name, slot in slots.items()}

    def owner(finder: str, place: int) -> str:
        return who[places[finder][BASE + place][1]]

    def given(to: str, finder: str) -> int:
        return sum(p[1] == slots[to] for p in places[finder].values())

    server, games = Server(folder, ap / "ArchipelagoServer.exe", data, T.A.port), {}
    try:
        for name in ("Ryu", "Nina"):
            (folder / name / "states").mkdir(parents=True)
            shutil.copy2(Path(T.A.work) / "states" / f"{T.A.state}.pst", folder / name / "states")
            games[name] = Game(T.A.state, slot=name, password=PASSWORD, work=str(folder / name))
        ryu, nina = games["Ryu"], games["Nina"]
        check("Ryu connects", ryu.told("connected as Ryu"))
        check("Nina connects, at the same time", nina.told("connected as Nina"))
        check("the room's DeathLink choice wins", ryu.told("DeathLink is on") and "DeathLink is on" not in nina.written())
        want = {"Ryu": 0, "Nina": 0}
        for name, g in games.items():
            for place in FIRST:
                to = owner(name, place)
                check(f"{name}'s place {place:#x}, for {to}, is told", g.open(place) and g.soon(lambda: server.wait(rf"{name} (sent .* to {to}|found their .*) \(", 1, 0.1)), g.words)
                if to in want:
                    want[to] += 1
        for name, g in games.items():
            check(f"{name} has {want[name]} so far", g.soon(lambda: g.taken() == want[name]), g.taken())

        finder = Finder(T.A.port)
        finder.send(cmd="LocationChecks", locations=finder.places)
        for name, g in games.items():
            more = given(name, "Finder")
            want[name] += more
            check(f"{name} gets {more} from ChecksFinder", g.soon(lambda: g.taken() == want[name], 60), g.taken())
            check("  and says who sent it", not more or "from Finder" in g.written())

        server.say("/hint Ryu Red Charm")
        check("a hint from the server", ryu.told("Hint: your Red Charm"))
        vitamin = nina.bag(2)
        server.say("/send Nina Vitamin")
        want["Nina"] += 1
        check("the host's /send", nina.soon(lambda: nina.taken() == want["Nina"]) and nina.bag(2) == vitamin + 1, nina.taken())

        server.stop()
        check("the lost connection is said", ryu.told("connection lost") and nina.told("connection lost"))
        at = CHESTS + (LATER & 0xFF) // 8
        ryu.write(at, bytes([ryu.u8(at) | 1 << LATER % 8]))
        server.start()
        check("back after a restart", ryu.told("connected as Ryu", 2, 45))
        if (to := owner("Ryu", LATER)) in want:
            want[to] += 1
        check("the place found meanwhile is told", ryu.soon(lambda: server.wait(r"Ryu (sent .* to \w+|found their .*) \(", len(FIRST) + 1, 0.1)))
        check("nothing twice", ryu.soon(lambda: ryu.taken() == want["Ryu"]) and not ryu.soon(lambda: ryu.taken() > want["Ryu"], 2), ryu.taken())
        check("Nina is back too", nina.told("connected as Nina", 2, 40) and nina.soon(lambda: nina.taken() == want["Nina"]), nina.taken())

        finder = Finder(T.A.port)
        finder.send(cmd="Bounce", tags=["DeathLink"], data={"time": time.time(), "source": "Finder", "cause": "Finder hit a mine"})
        check("DeathLink from another game", ryu.told("your party falls in the next battle"))
        nina.step(60)
        check("only for those who have it on", "falls in the next battle" not in nina.written())
        check("nothing went wrong meanwhile", not any("dispatch miss" in g.written().lower() for g in games.values()))
    finally:
        for g in games.values():
            g.close()
        if server.proc.poll() is None:
            server.stop()


def main() -> None:
    ap = str(Path(T.arguments(__doc__, ("state", {}), ("archipelago", {})).archipelago).resolve())
    if "programdata" in ap.lower() or not (Path(ap) / "ArchipelagoGenerate.exe").is_file():
        raise SystemExit("ARCHIPELAGO_FOLDER must be a copy of an install")
    folder = Path(T.A.work) / "ap" / "real"
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    play(folder, generate(Path(ap)), Path(ap))
    T.finish()


if __name__ == "__main__":
    main()
