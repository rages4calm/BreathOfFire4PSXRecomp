/* The randomizer's shuffle. No engine in it: the game and tools/rando/check.cpp run the same code.
 *
 * The method: seed text and choices become one 64-bit key (FNV-1a). Every group of things (places, shops, drops, lessons,
 * spells) has a random stream of its own made from that key (SplitMix64), so that switching the shops on does not change
 * where the chests' things go. Every group is shuffled within itself: nothing is lost and nothing is doubled. */
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#define BOF4_RANDO_GENERATOR "BOF4RANDO/1"

struct Bof4Thing {
    uint8_t kind, which, many;                          /* 0 item, 1 weapon, 2 armor, 3 accessory; 255 money: which and many are the amount */
    bool operator==(const Bof4Thing &) const = default;
};
struct Bof4Place { uint8_t hidden, number; Bof4Thing thing; uint16_t map; };
struct Bof4Map { uint16_t map; const char *name; };
struct Bof4Foe { uint16_t number; uint32_t health; Bof4Thing things[2]; };
struct Bof4Learned { uint8_t who, level, woken, spell; };

struct Bof4RandoChoice { bool chests = true, hidden = true, shops = false, drops = false, spells = false, masters = false, groups = false, music = false; };

constexpr int kRandoShops = 41, kRandoShopSize = 32, kRandoGroups = 8, kRandoGroupSize = 20;

const std::vector<Bof4Place> &bof4_rando_places();      /* the original game's */
const std::vector<Bof4Foe> &bof4_rando_foes();
const std::vector<Bof4Learned> &bof4_rando_learned();
const uint8_t *bof4_rando_goods();                      /* 41 shops of 32 bytes: how many, 0, then (which, kind) */
const char *bof4_rando_map(int map);

uint64_t bof4_rando_key(const std::string &seed, const Bof4RandoChoice &choice);
std::string bof4_rando_hash(uint64_t key);              /* eight letters and digits, the name of the save folder */

std::vector<Bof4Thing> bof4_rando_things(uint64_t key, const Bof4RandoChoice &choice);          /* by place */
bool bof4_rando_stays(const Bof4Thing &thing);          /* meat, straw and scrap: somebody may ask for them, so whoever leaves them behind goes on doing it */
std::vector<Bof4Foe> bof4_rando_drops(uint64_t key, const Bof4RandoChoice &choice);             /* by foe */
std::vector<uint8_t> bof4_rando_shops(uint64_t key, const Bof4RandoChoice &choice);             /* as bof4_rando_goods() */
bool bof4_rando_shop_stays(int shop);
/* lessons[a]: what a master teaches in place of skill a. */
std::vector<uint8_t> bof4_rando_lessons(uint64_t key, const Bof4RandoChoice &choice);
const std::vector<uint8_t> &bof4_rando_lesson_list();   /* every skill the masters teach */
std::vector<uint8_t> bof4_rando_spells(uint64_t key, const Bof4RandoChoice &choice);            /* by bof4_rando_learned() */
int bof4_rando_spell_kind(int spell);                   /* 0 healing, 1 helping and hindering, 2 attacking, 3 stays with who learns it */
/* tracks[t]: what a place plays in place of track t. A song with a fight in its file changes places only with others of these. */
std::vector<uint8_t> bof4_rando_tracks(uint64_t key, const Bof4RandoChoice &choice);
const std::vector<uint8_t> &bof4_rando_track_list(bool fights);
/* The eight groups a map's fights are drawn from: six times (which enemy, x, z), then how often in one part of the map and in the
 * other. Whoever stands with others in a group that can be drawn changes places with others of the same map. An enemy that is
 * always alone stays alone, and so does a group that only a scene uses. */
bool bof4_rando_original_groups(const uint8_t *groups);  /* whether they are as on the disc */
bool bof4_rando_groups(uint64_t key, const Bof4RandoChoice &choice, uint8_t *groups);
