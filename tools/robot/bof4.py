"""Drive a debug build of the game for testing: hidden, silent, one step at a time.

Only for testing: it needs the debug build (`tools/build.py --mode debug`), never a release.
The work folder holds saves, states and pictures, which are game data: keep it outside the repo.
Addresses marked (map) are facts from the documentation of github.com/plaught-armor/bof4-recomp.
"""
from __future__ import annotations

import json
import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import time

BUTTONS = {n: 1 << i for i, n in enumerate(
    "SELECT L3 R3 START UP RIGHT DOWN LEFT L2 R2 L1 R1 TRIANGLE CIRCLE CROSS SQUARE".split())}

GAME_MODE, FIELD_STATE = 0x80114850, 0x80114852        # (map) 1 loading, 2 field, 4 event, 5 battle, 6 camera turn, 7 shop
GAME_FRAME, MAP_ID = 0x80116B20, 0x80116BC4            # (map)


class Stuck(RuntimeError):
    pass


class Game:
    def __init__(self, exe, disc, work, load=None):
        self.work = Path(work).resolve()
        for name in ("cards", "shots", "states"):
            (self.work / name).mkdir(parents=True, exist_ok=True)
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            self.port = s.getsockname()[1]
        exe = Path(exe).resolve()
        env = dict(os.environ, PSX_X_DEBUG_PAUSE="1", SDL_AUDIODRIVER="dummy",
                   # a controller somebody plays another game with must not press buttons here
                   SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001", SDL_JOYSTICK_HIDAPI="0", SDL_XINPUT_ENABLED="0")
        self.log = open(self.work / "game.log", "w")
        flags = subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0
        self.process = subprocess.Popen(
            [str(exe), "--hidden-window", "--no-launcher", "--game", "game.toml", "--disc", str(Path(disc).resolve()),
             "--memcard-dir", str(self.work / "cards"), "--debug-port", str(self.port)],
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
            mask &= ~BUTTONS[b]
        while frames > 0:
            now = min(frames, 1000)
            self.frame = self.cmd("step", frames=now, buttons=f"0x{mask:04X}", wait=True)["frame"]
            frames -= now

    def tap(self, button, hold=4, wait=8):
        self.step(hold, button)
        self.step(wait)

    # --- memory -----------------------------------------------------------------------------
    def read(self, address, size):
        return bytes.fromhex(self.cmd("read_ram", addr=f"0x{address:08X}", len=size)["hex"])

    def write(self, address, data):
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
        for _ in range(120):
            self.step(1)
            now = self.cmd("savestate_status")
            if now["generation"] != before:
                if not now["last_ok"]:
                    raise Stuck(f"state {op} was refused")
                return
        raise Stuck(f"state {op} never happened")

    def _slot_file(self):
        found = sorted(self.work.rglob("*.pst"), key=lambda p: p.stat().st_mtime)
        found = [p for p in found if p.parent != self.work / "states"]
        if not found:
            raise Stuck("no state file")
        return found[-1]

    def save(self, name):
        self._slot("save")
        shutil.copy2(self._slot_file(), self.work / "states" / f"{name}.pst")

    def load(self, name):
        if not any(p.parent != self.work / "states" for p in self.work.rglob("*.pst")):
            self._slot("save")          # makes the slot file, so its place is known
        shutil.copy2(self.work / "states" / f"{name}.pst", self._slot_file())
        self._slot("load")
