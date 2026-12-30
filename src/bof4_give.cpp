/* Adding items and skills. The names are the game's own, so they are in the language of the player's disc.
 *
 * Left out are the three things the game itself does not let one sell and that belong to its small tasks: the Faerie Drop, the
 * Stamp Card and the Ship Parts. Important things have a bag of their own and are not offered at all: one too early would lead the
 * story astray. A skill becomes one the party knows, as when it is learned with eight others in the way; who uses it is chosen
 * under Skills at a camp, for one Aurum. Where the bags and the skills are is from the documentation of bof4-recomp and our own docs/FUNCTIONS.md. */
#include "bof4_where.h"
#include "bof4_give.h"
#include "bof4_names.h"
#include "bof4_options.h"
#include "mod_plugins.h"

#include <algorithm>

namespace {

constexpr uint32_t kMode = us(0x80114850), kField = us(0x80114870), kFrozen = us(0x801172AA), kOrder = us(0x8011B6B4);
constexpr uint32_t kBags = us(0x8011AD98), kAmounts = us(0x8011A914), kSeen = us(0x8011B5DC);
constexpr uint32_t kSkills = us(0x8011B5C8);               /* a bit for each skill from 84 on that somebody has learned */
constexpr int kFouLu = 6, kSkill = 4, kFirstSkill = 84, kMost = 99;

struct Kind { int first, end; const char *button; };
constexpr Kind kKinds[kGiveKinds] = {{1, 119, "Add an item"}, {1, 88, "Add a weapon"}, {1, 70, "Add armor"}, {1, 86, "Add an accessory"}, {kFirstSkill, 160, "Add a skill"}};
constexpr int kNotOffered[] = {78, 79, 80};            /* items: Faerie Drop, Stamp Card, Ship Parts */

uint8_t r8(uint32_t at) { return psx_mod_read_byte(at); }

bool offered(int kind, int number) { return kind || std::find(std::begin(kNotOffered), std::end(kNotOffered), number) == std::end(kNotOffered); }

int has(int kind, int number) {
    if (kind == kSkill) return r8(kSkills + (uint32_t)(number - kFirstSkill) / 8) >> (number - kFirstSkill) % 8 & 1;
    const uint32_t bag = kBags + 0x200u * (uint32_t)kind;
    for (uint32_t at = bag; at < bag + 0x100; at += 2) if (r8(at) == number) return r8(at + 1);
    return 0;
}

}  // namespace

/* The other side's bag lies right behind the one in use. Written here, because the game itself only knows the one in use. */
bool bof4_bag_add(bool foulu, int kind, int which, int many) {
    const bool other = foulu != (r8(kOrder) == kFouLu);
    const uint32_t bag = kBags + 0x200u * (uint32_t)kind + (other ? 0x100 : 0);
    uint32_t free = 0;
    for (uint32_t at = bag; at < bag + 0x100; at += 2) {
        if (r8(at) == which) {
            if (r8(at + 1) >= kMost) return false;
            psx_mod_write_byte(at + 1, (uint8_t)std::min(kMost, r8(at + 1) + many));
            return true;
        }
        if (!r8(at) && !free) free = at;
    }
    if (!free) return false;
    psx_mod_write_byte(free, (uint8_t)which);
    psx_mod_write_byte(free + 1, (uint8_t)many);
    if (!other) psx_mod_write_byte(kAmounts + (uint32_t)kind, (uint8_t)(r8(kAmounts + (uint32_t)kind) + 1));
    const uint32_t seen = kSeen + 16u * (uint32_t)kind + 4u * (uint32_t)(which >> 5);
    psx_mod_write_word(seen, psx_mod_read_word(seen) | 1u << (which & 31));
    return true;
}

bool bof4_give_on() { return bof4_option_index("cheats.give") > 0; }
bool bof4_give_ready() { return psx_mod_read_half(kMode) == 2 && !r8(kField) && !(psx_mod_read_half(kFrozen) & 0x40); }
const char *bof4_give_label(int kind) { return kKinds[kind].button; }

std::vector<Bof4Gift> bof4_gifts(int kind) {
    std::vector<Bof4Gift> all;
    for (int i = kKinds[kind].first; i < kKinds[kind].end; ++i)
        if (offered(kind, i))
            if (std::string name = bof4_called(kind, i); !name.empty()) all.push_back({i, name, has(kind, i)});
    return all;
}

std::string bof4_give(int kind, int number) {
    if (kind < 0 || kind >= kGiveKinds || number < kKinds[kind].first || number >= kKinds[kind].end || !offered(kind, number)) return "";
    if (!bof4_give_ready()) return "Not now.";
    const std::string name = bof4_called(kind, number);
    const int had = has(kind, number);
    if (kind == kSkill) {
        if (had) return "The party knows " + name + " already.";
        const uint32_t at = kSkills + (uint32_t)(number - kFirstSkill) / 8;
        psx_mod_write_byte(at, (uint8_t)(r8(at) | 1 << (number - kFirstSkill) % 8));
        return "The party knows " + name + " now.";
    }
    if (had >= kMost) return "No more than 99 of one kind.";
    if (!bof4_bag_add(r8(kOrder) == kFouLu, kind, number, 1)) return "The bag is full.";
    return had ? name + ": you have " + std::to_string(had + 1) + " now." : name + " is in your bag now.";
}
