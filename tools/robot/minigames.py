"""The games within the game, played with the controller. play() is asked whenever nothing else is known to do, walk()
when the party can walk.

Where each one keeps its state comes from the documentation of bof4-recomp.
"""
CONTEST_CALL, CONTEST = 0x801FA718, 0x801FA810      # drinking in Sarai's tavern: +0 the phase (2: pick a drink), +4 the last one
BROKER_PHASES, BROKER = 0x801F26B4, 0x801F26D4      # guessing the price of what a man in Sarai knows
SAND = 0x41D                                        # looking for things in the sand with a shovel and a dog
PAID, OFFER, DIGIT, PRICE = 0x801F26CE, 0x801F26D0, 0x801F26D6, 123


def contest(g):
    """The same drink twice in a row costs points; CIRCLE and TRIANGLE by turns win in six."""
    if g.u32(CONTEST_CALL) != 0x801F8A28 or not 0 < g.u8(CONTEST) < 16:
        return False
    if g.u8(CONTEST) == 2:
        g.contest = getattr(g, "contest", 0) + 1
        g.tap("CIRCLE" if g.contest % 2 else "TRIANGLE", 4, 20)
    else:
        g.step(10)
    return True


def broker(g):
    """Offer what is missing to the price, digit by digit: UP adds one to it, LEFT goes to the next higher one."""
    if g.u32(BROKER_PHASES + 4) != 0x801F1428 or g.u8(BROKER) != 1:
        return False
    missing, offer, digit = PRICE - g.u16(PAID), g.u16(OFFER), g.u8(DIGIT)
    if missing <= 0 or offer == missing:
        g.tap("CROSS", 4, 30)
    elif missing // 10 ** digit % 10 != offer // 10 ** digit % 10:
        g.tap("UP", 4, 8)
    else:
        g.tap("LEFT", 4, 8)
    return True


def dig(g):
    """The part for the sandflier lies where the dog stops: (42, 15), from the map's own code (0x801F0F7C)."""
    bits = g.story().get(4, ())
    if g.state()["map"] != SAND or 16 not in bits or 19 in bits or not g.go((42, 15)):
        return False
    g.tap("CROSS", 4, 60)
    return True


GAMES = [contest, broker]


def play(g):
    return any(game(g) for game in GAMES)


def walk(g):
    return dig(g)
