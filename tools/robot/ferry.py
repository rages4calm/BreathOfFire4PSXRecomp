"""The ferries of Shan River: rafts on a rope. CROSS drives one on, and it stops when CROSS is let go. Trunks drift down the
river across two of the ropes; who runs into one is carried off on it, so the raft waits until it has passed."""
MAP, RAFT, TRUNKS = 0x434, 45, (1, 2)


def _raft(g, x, z):
    """The raft the party stands on: its near corner is one row up."""
    return next((p for p in g.people() if p["kind"] == "thing" and p["type"] == RAFT and abs(p["h"]) < 0.5
                 and abs(p["z"] + 1 - z) < 0.3 and -0.3 < x - p["x"] < 3), None)


def ride(g):
    """For minigames.py: across the river. "on" while on the way, False when the party is on no raft."""
    s = g.state()
    if s["map"] != MAP or s["mode"] != "field" or s["free"] or not (raft := _raft(g, s["x"], s["z"])):
        return False
    way, before = 0, {}
    for _ in range(600):
        s = g.state()
        if s["map"] != MAP or s["mode"] != "field" or s["free"] or not (new := _raft(g, s["x"], s["z"])):
            break
        way = (new["x"] > raft["x"]) - (new["x"] < raft["x"]) or way
        raft, wait = new, False
        for p in g.people():
            if p["kind"] == "person" and p["slot"] in TRUNKS:
                moves = before.get(p["slot"], p["z"]) != p["z"]
                before[p["slot"]] = p["z"]
                ahead = (p["x"] - raft["x"] - 1.5) * (way or 1)       # from the middle of the raft, which is three wide
                wait |= moves and 1.5 < ahead < 5 and p["z"] > raft["z"] - 2
        g.step(6, *([] if wait else ["CROSS"]))
    return "on"
