"""Breath of Fire IV (PlayStation, USA) for Archipelago, played with the Breath of Fire IV recomp's built-in client.

Locations are the chests, the hiding places and the seven points where the game hands over a story item that opens the way
(data.py, made by tools/apworld/gen_data.py; no disc is needed to generate). The story is a line, and those seven items are
its gates: each was read in the game's code and tried in the running game (docs/ARCHIPELAGO.md). Everything else the story
needs is given by the story itself and stays where it is. The goal is the end of the story, either of the two."""
from __future__ import annotations

from collections.abc import Mapping
from typing import Any

from BaseClasses import Item, ItemClassification, Location, Region, Tutorial
from worlds.AutoWorld import WebWorld, World

from . import data
from .options import Bof4Options, StoryItems

GAME = "Breath of Fire IV"
BASE = 0x0B4F0000        # src/bof4_ap.cpp has the same
MONEY, KEY_ITEM, ONE_MORE = 0x400, 0x600, 0x1000        # how many of an item: ONE_MORE for each above the first
WORLD_VERSION = "0.1.0"

# The story's stretches. Each needs the item before it, and everything the stretches before it need.
STAGES = ("From the desert to Wyndia", "Through the Tower of Wind", "Across the sands and the sea", "The tomb, behind the first seal",
          "From the tomb to the castle", "The castle, behind the blue seals", "Behind the yellow seals", "Behind the red seals")
GATES = ("Wind Flute", "Bond", "Bead", "Bead", "Blue Charm", "Yellow Charm", "Red Charm")

# Items that raise something for good, and the metal that teaches skills.
LASTING = frozenset(("Life Shard", "Magic Shard", "Power food", "Protein", "Swallow Eye", "Fish-head", "Aurum"))


def kind(item: int) -> str:
    item %= ONE_MORE
    return "Story Items" if item >= KEY_ITEM else "Zenny" if item >= MONEY else ("Items", "Weapons", "Armor", "Accessories")[item >> 8]


def classification_of(item: int) -> ItemClassification:
    if kind(item) == "Story Items":
        return ItemClassification.progression
    if kind(item) in ("Weapons", "Armor", "Accessories") or data.ITEMS[item].split(" x")[0] in LASTING:
        return ItemClassification.useful
    return ItemClassification.filler


NUMBER_OF = {name: item for item, name in data.ITEMS.items()}


def _groups(pairs: list[tuple[str, str]]) -> dict[str, set[str]]:
    out: dict[str, set[str]] = {}
    for group, name in pairs:
        out.setdefault(group, set()).add(name)
    return out


class Bof4Item(Item):
    game = GAME


class Bof4Location(Location):
    game = GAME


class Bof4Web(WebWorld):
    theme = "stone"
    tutorials = [Tutorial(
        "Setup Guide", "Playing Breath of Fire IV in Archipelago with the Breath of Fire IV recomp's built-in client.",
        "English", "setup_en.md", "setup/en", ["Breath of Fire IV Recomp"])]


class Bof4World(World):
    """Nina and Cray look for a lost princess and find Ryu, who fell from the sky and does not know who he is. Far away an
    emperor wakes after centuries, and both of them are one half of the same dragon."""
    game = GAME
    web = Bof4Web()
    options_dataclass = Bof4Options
    options: Bof4Options
    item_name_to_id = {name: BASE + item for item, name in data.ITEMS.items()}
    location_name_to_id = {row[1]: row[0] for row in data.LOCATIONS}
    item_name_groups = _groups([(kind(item), name) for item, name in data.ITEMS.items()])
    location_name_groups = _groups([(row[1].split(" - ")[0], row[1]) for row in data.LOCATIONS])
    required_client_version = (0, 6, 8)
    topology_present = True

    def _shuffled(self) -> bool:
        return self.options.story_items.value == StoryItems.option_shuffled

    def _event(self, region: Region, name: str, item: str) -> None:
        location = Bof4Location(self.player, name, None, region)
        location.place_locked_item(Bof4Item(item, ItemClassification.progression, None, self.player))
        region.locations.append(location)

    def create_regions(self) -> None:
        player = self.player
        menu = Region("Menu", player, self.multiworld)
        stages = [Region(name, player, self.multiworld) for name in STAGES]
        self.multiworld.regions += [menu, *stages]
        menu.connect(stages[0])
        for i, gate in enumerate(GATES):                     # the second Bead needs the first to be in its place
            many = GATES[:i + 1].count(gate)
            stages[i].connect(stages[i + 1], f"{gate} {many} opens {STAGES[i + 1]}" if GATES.count(gate) > 1 else f"{gate} opens {STAGES[i + 1]}",
                              lambda state, gate=gate, many=many: state.has(gate, player, many))

        others = bool(self.options.progression_in_world)
        for id_, name, stage, missable, item in data.LOCATIONS:
            region = stages[stage]
            if kind(item) == "Story Items" and not self._shuffled():    # it stays: an event, not a location
                self._event(region, f"{name} (vanilla)", data.ITEMS[item])
                continue
            location = Bof4Location(player, name, id_, region)
            if missable:
                location.item_rule = lambda item: not item.advancement
            elif not others:
                location.item_rule = lambda item: not item.advancement or item.player == player
            region.locations.append(location)
        self._event(stages[-1], "The end of the story", "Victory")

    def create_item(self, name: str) -> Bof4Item:
        return Bof4Item(name, classification_of(NUMBER_OF[name]), self.item_name_to_id[name], self.player)

    def create_items(self) -> None:
        self.multiworld.itempool += [self.create_item(data.ITEMS[item]) for *_, item in data.LOCATIONS
                                     if kind(item) != "Story Items" or self._shuffled()]

    def set_rules(self) -> None:
        self.multiworld.completion_condition[self.player] = lambda state: state.has("Victory", self.player)

    def get_filler_item_name(self) -> str:
        return "Vitamin"

    def fill_slot_data(self) -> Mapping[str, Any]:
        return {
            "world_version": WORLD_VERSION,
            "story_items": "shuffled" if self._shuffled() else "vanilla",
            "progression_in_world": bool(self.options.progression_in_world),
            "death_link": bool(self.options.death_link),
        }
