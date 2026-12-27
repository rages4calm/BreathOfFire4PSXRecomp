/* Archipelago, the game's side. The protocol and the socket are bof4_ap_net.c, on a thread of its own.
 *
 * PLACES. Location id = BASE + kind << 12 + number: 1 chest and 2 hiding place (the bit the save keeps for it), 4 story item
 *   (kKeys). A place shows the name of what lies there and gives nothing: the server sends every item, ours too. Found places
 *   are read from the save's own bits twice a second.
 * ITEMS. BASE + (how many - 1) << 12 + kind << 8 + item (0 item, 1 weapon, 2 armor, 3 accessory), $400 + money / 20, $600 + story item.
 *   They go into the bag one at a time while the player can walk. A full bag waits.
 * TWO BAGS. Fou-Lu has one of his own. What he finds for himself goes there, everything else to Ryu's party, also while Fou-Lu walks.
 * STORY ITEMS. Seven of them open the way (docs/ARCHIPELAGO.md). The seals of the castle and the tomb ask for theirs by themselves. The
 *   other two ways ask a story bit that says the item was handed over: without the item in the bag it reads as not set there, and only there.
 *   The Crank stays where it is: at the dam the party stands behind closed gates until it turns the handle, and could not go and look for it.
 * WHAT THE SAVE KNOWS. No code of the game names the 14 bytes of the save at 8011B6E8 (the 40 before them are the insurance). How many
 *   items were taken stands there, so it is right after any load; an older save gets back what came after it. */
#include "bof4_ap.h"
#include "bof4_ap_net.h"
#include "bof4_options.h"
#include "bof4_rando.h"
#include "cpu_state.h"
#include "func_override.h"
#include "host_osd.h"
#include "mod_plugins.h"

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincrypt.h>
#endif

namespace {
constexpr const char *kApGame = "Breath of Fire IV";
constexpr int64_t BASE = 0x0B4F0000;                    /* tools/apworld/bof4/__init__.py has the same */
enum Kind { CHEST = 1, HIDDEN = 2, KEY = 4 };
enum { MONEY = 0x400, KEYS = 0x600, ONE_MORE = 0x1000, MONEY_UNIT = 20 };
enum { FIELD = 2, BATTLE = 5 };

constexpr uint32_t kMode = 0x80114850, kField = 0x80114870, kMap = 0x8011C944, kFrozen = 0x801172AA, kOrder = 0x8011B6B4;
constexpr uint32_t kMoneyAt = 0x8011AD80, kClock = 0x8011AD90, kBags = 0x8011AD98, kKeyBag = 0x8011B598, kSeen = 0x8011B5DC, kAmounts = 0x8011A914;
constexpr uint32_t kChestBits = 0x8011B63C, kHiddenBits = 0x8011B65C, kStory = 0x8011B7D0;
constexpr uint32_t kBattle = 0x8011DED4, kParty = 0x801C79B8, kMember = 0x1A4, kHp = 0xB0;
constexpr uint32_t kName = 0x8001DF00;                  /* ours: the name of what lies in the place that is being opened */
constexpr uint32_t kGetName = 0x80193704, kAddKey = 0x80194CD0, kHasKey = 0x80194D6C, kBit = 0x80191828, kAsk = 0x801E1288;
constexpr uint32_t kGetNameIs[] = {0x3C038002, 0x34631800, 0x308400FF, 0x00042080}, kAddKeyIs[] = {0x27BDFFE8, 0x3C02801A, 0x8C43BB5C, 0x24050018};
constexpr uint32_t kHasKeyIs[] = {0x00003021, 0x3C02801A, 0x8C45BB5C, 0x24030018}, kBitIs[] = {0x30A200FF, 0x000210C2, 0x00822021, 0x90820000};
constexpr uint32_t kAskIs[] = {0x27BDFFE0, 0xAFB10014, 0x00008821, 0x308300FF};
constexpr int kFouLu = 6, kCredits = 0x48F, kLost = 6;

/* In the order of the story. `item`: the key item. `map`: where the game hands it over. `shown`: who asks there whether it is in the bag to
 * see whether it was handed over. `way`, `asks`, `bit`: on this map the story bit `bit` (area << 3 | bit) opens the way when it is asked from
 * there (0: from anywhere); 0: the way asks for the item itself. */
struct Key { uint8_t id, item; int map; const char *name; uint32_t shown; int way; uint32_t asks; int bit; const char *shut; };
constexpr Key kKeys[] = {
    {1, 7, 0x47C, "Wind Flute", 0, 0x1017, 0x801F0BA0, 10 << 8 | 3, "Only the Wind Flute opens the Tower of Wind"},
    {2, 43, 0x1020, "Bond", 0, 0x222, 0, 14 << 8 | 1, "Nobody sells a sandflier without the Bond"},
    {3, 42, 0x427, "Bead", 0, 0, 0, 0, ""},
    {4, 42, 0x428, "Bead", 0, 0, 0, 0, ""},
    {5, 21, 0x4A1, "Blue Charm", 0x801F0904, 0, 0, 0, ""},
    {6, 22, 0x4AE, "Yellow Charm", 0x801F14FC, 0, 0, 0, ""},
    {7, 23, 0x4AF, "Red Charm", 0x801F0BBC, 0, 0, 0, ""},
};
constexpr int kCount = (int)std::size(kKeys);

constexpr uint32_t kBlock = 0x8011B6E8, kIndex = kBlock + 2, kRoom = kBlock + 4, kReached = kBlock + 8, kGiven = kBlock + 10, kDone = kBlock + 12, kBlockEnd = kBlock + 14;
constexpr int kMagic = 0x3441;                          /* "A4" */

struct Place { Kind kind; int number; bool sent = false; };
/* bof4_ap_start() fills them before main(): made at first use, because a constructor of this file could still run after it. */
std::vector<Place> &our_places() { static std::vector<Place> places; return places; }
std::string &our_slot() { static std::string slot; return slot; }
const char *s_off = "Off";
bool s_on = false, s_quiet = true, s_goal = false, s_wrong_room = false;
int s_me = 0;                                           /* our slot, also while the connection is lost */
uint32_t s_room = 0;                                    /* the room the save folder is for; 0 while no server has ever answered */
bool s_here = false;                                    /* a place of the room is being opened */
int s_death = 0;                                        /* 1: waits for a battle, 2: the party is falling */

uint8_t r8(uint32_t a) { return psx_mod_read_byte(a); }
int r16(uint32_t a) { return psx_mod_read_half(a); }
uint32_t r32(uint32_t a) { return psx_mod_read_word(a); }
void w8(uint32_t a, uint32_t v) { psx_mod_write_byte(a, (uint8_t)v); }
void w16(uint32_t a, uint32_t v) { psx_mod_write_half(a, (uint16_t)v); }
void w32(uint32_t a, uint32_t v) { psx_mod_write_word(a, v); }
bool bit(uint32_t at, int n) { return r8(at + (uint32_t)n / 8) >> (n % 8) & 1; }

void say(int ms, const char *form, ...) {
    char text[400];
    va_list list;
    va_start(list, form);
    std::vsnprintf(text, sizeof text, form, list);
    va_end(list);
    host_osd_push(text, ms);
    std::fprintf(stderr, "[ap] %s\n", text);
}

/* ---- what the save knows */
int taken() { return r16(kIndex); }

/* A new game has no block yet: it starts at the first item. False when this save belongs to another room. */
bool save_ready() {
    static uint32_t told = 0;
    if (r16(kBlock) != kMagic) {
        for (uint32_t at = kIndex; at < kBlockEnd; at += 2) w16(at, 0);
        w16(kBlock, kMagic);
    }
    if (!s_room) return true;
    if (!r32(kRoom)) w32(kRoom, s_room);
    if (r32(kRoom) == s_room) return true;
    if (told != r32(kRoom)) say(8000, "Archipelago: this save belongs to another room, so nothing is sent or received");
    told = r32(kRoom);
    return false;
}

/* ---- places and names */
int64_t id_of(const Place &p) { return BASE + ((int64_t)p.kind << 12) + p.number; }
/* Until the room has told its list, every place is its own but the story items. */
bool in_room(Kind kind, int number) {
    const int r = Bof4ApNetLocationInRoom(BASE + ((int64_t)kind << 12) + number);
    return r < 0 ? kind != KEY : r;
}
bool ours(int64_t item) { return item > BASE && item < BASE + 0x64000; }

/* Whichever language is in the player's game. */
std::string game_name(int kind, int which) {
    const uint32_t list = 0x80021800 + r32(0x80021800 + 4 * (uint32_t)kind);
    std::string out;
    if (list >> 24 != 0x80) return out;
    const uint32_t at = list + (uint32_t)r16(list + 2 * (uint32_t)which);
    for (uint32_t i = 0; i < 24; ++i) {
        const int c = r8(at + i);
        if (!c) break;
        if (c >= 32 && c < 127) out += (char)c;
    }
    return out;
}
std::string own_name(int id) {
    const int many = id / ONE_MORE + 1, one = id % ONE_MORE;
    if (one >= KEYS) { for (const Key &k : kKeys) if (k.id == one - KEYS) return k.name; return "?"; }
    if (one >= MONEY) return std::to_string((one - MONEY) * MONEY_UNIT) + " Zenny";
    return game_name(one >> 8, one & 0xFF) + (many > 1 ? " x" + std::to_string(many) : "");
}
std::string item_name(int64_t item, int player) {
    char text[96];
    if (Bof4ApNetItemName(item, player, text, sizeof text)) return text;
    if (ours(item) && Bof4ApNetPlayerGameIs(player, kApGame)) return own_name((int)(item - BASE));
    return "item " + std::to_string(item);
}
std::string player_name(int player) {
    char text[64];
    return Bof4ApNetPlayerName(player, text, sizeof text) ? text : "player " + std::to_string(player);
}

/* The line in the game's window has room for so many letters: later words lose their vowels, then the first is cut. Some of the signs mean
 * something else to the game, so only letters, digits and a few others stay. */
constexpr size_t kLetters = 20;
std::string short_name(const std::string &full) {
    std::string plain;
    for (const char c : full) if (std::isalnum((unsigned char)c) || std::strchr(" '-.!?,:", c)) plain += c;
    if (plain.size() <= kLetters) return plain;
    std::vector<std::string> words;
    std::string word;
    for (const char c : plain + " ") {
        if (std::isalnum((unsigned char)c)) word += c;
        else if (c != '\'' && !word.empty()) { word[0] = (char)std::toupper((unsigned char)word[0]); words.push_back(word); word.clear(); }
    }
    if (words.empty()) return "Item";
    size_t rest = 0;
    for (size_t i = 1; i < words.size(); ++i) {
        std::string s(1, words[i][0]);
        for (size_t j = 1; j < words[i].size(); ++j) if (!std::strchr("aeiouAEIOU", words[i][j])) s += words[i][j];
        rest += (words[i] = s).size();
    }
    if (words[0].size() + rest > kLetters) words[0].resize(rest < kLetters - 4 ? std::min(words[0].size(), kLetters - rest) : std::min<size_t>(words[0].size(), 5));
    std::string out;
    for (const auto &w : words) out += w;
    return out.substr(0, kLetters);
}
/* The window has a line of its own for how many there are. */
int show_name(Kind kind, int number) {
    Bof4ApNetItem it;
    int many = 1;
    std::string name = "a thing";
    if (Bof4ApNetScout(BASE + ((int64_t)kind << 12) + number, &it)) {
        const int id = ours(it.item) && Bof4ApNetPlayerGameIs(it.player, kApGame) ? (int)(it.item - BASE) : 0;
        if (id % ONE_MORE && id % ONE_MORE < MONEY) many += id / ONE_MORE;
        name = short_name(many > 1 ? own_name(id % ONE_MORE) : item_name(it.item, it.player));
    }
    if (name.empty()) name = "a thing";
    for (uint32_t i = 0; i <= kLetters; ++i) w8(kName + i, i < name.size() ? (uint8_t)name[i] : 0);
    return many;
}

/* ---- story items */
bool in_bag(int item) {                                 /* Ryu's party's: the first half is the bag of whoever walks now */
    const uint32_t at = kKeyBag + (r8(kOrder) == kFouLu ? 24 : 0);
    for (uint32_t i = 0; i < 24; ++i) if (r8(at + i) == item) return true;
    return false;
}
void give_key(int item) {
    const bool foulu = r8(kOrder) == kFouLu;
    const uint32_t at = kKeyBag + (foulu ? 24 : 0);
    for (uint32_t i = 0; i < 24; ++i)
        if (!r8(at + i)) { w8(at + i, (uint32_t)item); if (!foulu) w8(kAmounts + 4, r8(kAmounts + 4) + 1u); return; }
}
/* The game hands over a story item: the place is found, and the item comes from the server. Before any server has answered
 * nobody knows whether the room shuffles them: nothing is given now, and make_good() does it when the room leaves them alone. */
int add_key(CPUState *cpu) {
    if (!s_on) return 0;
    const int item = cpu->gpr[4] & 0xFF, map = r16(kMap);
    for (int k = 0; k < kCount; ++k) {
        if (kKeys[k].item != item || kKeys[k].map != map) continue;
        if (Bof4ApNetLocationInRoom(BASE + (KEY << 12) + kKeys[k].id) == 0 || !save_ready()) return 0;
        w16(kReached, (uint32_t)r16(kReached) | 1u << k);
        std::fprintf(stderr, "[ap] the story reached the %s\n", kKeys[k].name);
        return 1;
    }
    return 0;
}
/* What shows the item there is gone once it was handed over, also when the item itself lies elsewhere, and is there as long as it was not. */
int has_key(CPUState *cpu) {
    if (!s_on) return 0;
    const int map = r16(kMap);
    for (int k = 0; k < kCount; ++k) {
        if (!kKeys[k].shown || kKeys[k].map != map || cpu->gpr[31] != kKeys[k].shown) continue;
        if (Bof4ApNetLocationInRoom(BASE + (KEY << 12) + kKeys[k].id) == 0 || !save_ready()) return 0;
        cpu->gpr[2] = (uint32_t)(r16(kReached) >> k & 1);
        return 1;
    }
    return 0;
}
/* Is this way shut, though the story bit says it is open? */
const Key *shut(uint32_t from, uint32_t area, int number) {
    const int map = r16(kMap);
    for (int k = 0; k < kCount; ++k) {
        const Key &key = kKeys[k];
        if (!key.way || key.way != map || (key.asks && key.asks != from) || area != kStory + 4u * (uint32_t)(key.bit >> 8) || number != (key.bit & 0xFF)) continue;
        if (!(r16(kReached) >> k & 1) || in_bag(key.item) || Bof4ApNetLocationInRoom(BASE + (KEY << 12) + key.id) == 0) return nullptr;
        return &key;
    }
    return nullptr;
}
int s_shut = -1;                                        /* the map where that was said: once for every time they come there */
void say_shut(const Key &key) {
    if (s_shut == key.way) return;
    s_shut = key.way;
    say(6000, "%s", key.shut);
}
int test_bit(CPUState *cpu) {
    if (!s_on) return 0;
    const Key *key = shut(cpu->gpr[31], cpu->gpr[4], cpu->gpr[5] & 0xFF);
    if (!key || !key->asks || !bit(cpu->gpr[4], (int)(cpu->gpr[5] & 0xFF))) return 0;
    say_shut(*key);
    cpu->gpr[2] = 0;
    return 1;
}
/* A question in a script or in the list of who stands on a map. The bit is taken away while the game looks for the answer. */
int ask(CPUState *cpu) {
    if (!s_on || (cpu->gpr[4] & 0xFF) != 14) return 0;
    for (const Key &key : kKeys) {
        if (!key.way || key.asks || key.way != r16(kMap)) continue;
        const uint32_t area = kStory + 4u * (uint32_t)(key.bit >> 8), at = area + (uint32_t)(key.bit & 0xFF) / 8;
        const uint8_t was = r8(at), mark = (uint8_t)(1 << (key.bit & 7));
        if (!(was & mark) || !shut(0, area, key.bit & 0xFF)) continue;
        say_shut(key);
        w8(at, was & ~mark);
        func_override_call_original(cpu);
        w8(at, r8(at) | mark);
        return 1;
    }
    return 0;
}

/* ---- opening a place */
int get_name(CPUState *cpu) {
    if (!s_here) return 0;
    cpu->gpr[2] = kName;
    return 1;
}

/* ---- found places */
bool found(const Place &p) {
    switch (p.kind) {
    case CHEST: return bit(kChestBits, p.number);
    case HIDDEN: return bit(kHiddenBits, p.number);
    default: return r16(kReached) >> (p.number - 1) & 1;
    }
}
void scan() {
    if (Bof4ApNetLocationInRoom(BASE) < 0) return;      /* the room's list is not there yet */
    for (const Place &p : our_places())
        if (p.sent && !found(p)) {                      /* an older save was loaded */
            for (Place &q : our_places()) q.sent = false;
            s_quiet = true;
            break;
        }
    std::vector<int64_t> ids;
    for (Place &p : our_places()) {
        if (p.sent || !found(p)) continue;
        p.sent = true;
        if (!in_room(p.kind, p.number)) continue;
        ids.push_back(id_of(p));
        Bof4ApNetItem it;
        if (!s_quiet && Bof4ApNetScout(id_of(p), &it) && it.player != s_me)
            say(5000, "Sent %s to %s", item_name(it.item, it.player).c_str(), player_name(it.player).c_str());
    }
    s_quiet = false;
    if (!ids.empty()) Bof4ApNetCheckLocations(ids.data(), (int)ids.size());
}

/* ---- items coming in */
bool walking() {
    static int map = -1, still = 0;
    const int here = r16(kMap);
    if (r16(kMode) != FIELD || r8(kField) || r16(kFrozen) & 0x40 || here != map) { map = here; still = 0; return false; }
    return ++still >= 20;
}
/* The other bag lies right behind the one in use. Written here, because the game itself only knows the one in use. False: it is full. */
bool into_bag(bool foulu, int kind, int which, int many) {
    const bool other = foulu != (r8(kOrder) == kFouLu);
    const uint32_t bag = kBags + 0x200u * (uint32_t)kind + (other ? 0x100 : 0);
    uint32_t free = 0;
    for (uint32_t at = bag; at < bag + 0x100; at += 2) {
        if (r8(at) == which) {
            if (r8(at + 1) >= 99) return false;
            w8(at + 1, std::min<uint32_t>(99, r8(at + 1) + (uint32_t)many));
            return true;
        }
        if (!r8(at) && !free) free = at;
    }
    if (!free) return false;
    w8(free, (uint32_t)which);
    w8(free + 1, (uint32_t)many);
    if (!other) w8(kAmounts + (uint32_t)kind, r8(kAmounts + (uint32_t)kind) + 1u);
    const uint32_t seen = kSeen + 16u * (uint32_t)kind + 4u * (uint32_t)(which >> 5);
    w32(seen, r32(seen) | 1u << (which & 31));
    return true;
}
/* Reached before any server answered, in a room that leaves the story items alone: the game's own. */
bool make_good() {
    if (Bof4ApNetLocationInRoom(BASE) < 0) return false;
    for (int k = 0; k < kCount; ++k) {
        const uint32_t mark = 1u << k;
        if (!((uint32_t)r16(kReached) & mark) || (uint32_t)r16(kGiven) & mark || Bof4ApNetLocationInRoom(BASE + (KEY << 12) + kKeys[k].id) != 0) continue;
        w16(kGiven, (uint32_t)r16(kGiven) | mark);
        give_key(kKeys[k].item);
        return true;
    }
    return false;
}
void deliver() {
    static int wait = 0, full = -1;
    if (wait > 0) { --wait; return; }
    if (make_good()) { wait = 10; return; }
    const int index = taken();
    Bof4ApNetItem it;
    if (index >= Bof4ApNetReceivedCount() || !Bof4ApNetReceived(index, &it)) return;
    wait = 10;
    const std::string name = item_name(it.item, s_me);
    const std::string from = it.player == s_me ? "" : " from " + player_name(it.player);
    const int id = ours(it.item) ? (int)(it.item - BASE) : 0, one = id % ONE_MORE, many = id / ONE_MORE + 1;
    const bool foulu = it.player == s_me && r8(kOrder) == kFouLu;
    if (one > 0 && one < MONEY) {
        if (!into_bag(foulu, one >> 8, one & 0xFF, many)) {
            if (full != index) say(8000, "%s is full. Make room for %s", foulu ? "Fou-Lu's bag" : "Your bag", name.c_str());
            full = index;
            wait = 60;
            return;
        }
    } else if (one >= MONEY && one < KEYS) {
        const uint32_t purse = kMoneyAt + (foulu == (r8(kOrder) == kFouLu) ? 0 : 4);
        w32(purse, std::min<uint32_t>(r32(purse) + (uint32_t)(one - MONEY) * MONEY_UNIT, 99999999));
    } else {
        const Key *key = nullptr;
        for (const Key &k : kKeys) if (one == KEYS + k.id) key = &k;
        if (key) give_key(key->item);
        else std::fprintf(stderr, "[ap] item %lld is not one of this game's; skipped\n", (long long)it.item);
    }
    if (id) say(one >= KEYS ? 7000 : 5000, "Got %s%s%s", one >= KEYS ? "the " : "", name.c_str(), from.c_str());
    w16(kIndex, (uint32_t)index + 1);
}

/* ---- DeathLink: everybody's health is taken while the commands of a battle are chosen, and the game ends it as any lost one at the end
 * of the turn. Outside battle nobody can fall, so it waits for the next. */
void deaths() {
    char source[64], cause[160];
    static bool told = false;
    const bool battle = r16(kMode) == BATTLE;
    const int phase = battle ? r8(kBattle) : 0;
    if (Bof4ApNetTakeDeath(source, sizeof source, cause, sizeof cause) && !s_death) {
        s_death = 1;
        say(7000, "DeathLink from %s: your party falls %s", source, battle ? "at the end of this turn" : "in the next battle");
    }
    static int wanted = -1;                             /* switched in the menu */
    if (const int now = bof4_option_index("archipelago.deathlink"); now != wanted) { if (wanted >= 0) Bof4ApNetSetDeathLink(now); wanted = now; }
    if (!Bof4ApNetDeathLink() && s_death == 1) s_death = 0;
    if (s_death == 1 && phase == 1) s_death = 2;
    if (s_death == 2 && phase >= 1 && phase < kLost)
        for (uint32_t who = kParty; who < kParty + 6 * kMember; who += kMember) if (r8(who) & 1) w32(who + kHp, 0);
    /* The words GAME OVER: a fight that the story wants lost never comes to them. */
    if (phase == kLost && r8(kBattle + 2) == 2) {
        if (!told && s_death != 2 && Bof4ApNetDeathLink()) {
            Bof4ApNetSendDeath((our_slot() + "'s party fell in battle").c_str());
            say(5000, "DeathLink sent: your party fell");
        }
        told = true;
    } else told = false;
    if (!battle && s_death == 2) s_death = 0;
}

/* ---- the connection */
void hints() {
    Bof4ApNetHint h;
    char place[128];
    if (!Bof4ApNetTakeHint(&h)) return;
    const std::string item = item_name(h.item.item, h.receiver), who = player_name(h.item.player);
    if (!Bof4ApNetLocationName(h.item.location, h.item.player, place, sizeof place)) std::snprintf(place, sizeof place, "place %lld", (long long)h.item.location);
    if (h.receiver != s_me) say(9000, "Hint: %s's %s is at %s", player_name(h.receiver).c_str(), item.c_str(), place);
    else if (h.item.player == s_me) say(9000, "Hint: your %s is at %s", item.c_str(), place);
    else say(9000, "Hint: your %s is with %s at %s", item.c_str(), who.c_str(), place);
}
uint32_t sum(const std::string &seed) {
    uint32_t h = 2166136261u;
    for (const char c : seed) h = (h ^ (uint8_t)c) * 16777619u;
    return h ? h : 1;
}
std::string refusal(const std::string &why) {
    if (why.find("InvalidPassword") != std::string::npos) return "the password is wrong. The launcher takes a new one";
    if (why.find("InvalidSlot") != std::string::npos) return "nobody in this room is called " + our_slot();
    if (why.find("InvalidGame") != std::string::npos) return our_slot() + " plays another game in this room";
    if (why.find("IncompatibleVersion") != std::string::npos) return "the server is too old or too new for this game";
    return why;
}
void first_room(const std::string &room);
void connection() {
    static int last = -1;
    char text[160], seed[96];
    const int state = Bof4ApNetStatus(text, sizeof text);
    if (state == last) return;
    if (state == kBof4ApNet_Connected) {
        s_me = Bof4ApNetSlot();
        if (Bof4ApNetWaitRoom(0, seed, sizeof seed) && seed[0]) {
            if (!s_room) { s_room = sum(seed); first_room(seed); }     /* started without a server: the game played so far goes to this room */
            s_wrong_room = sum(seed) != s_room;
        }
        if (const int link = Bof4ApNetSlotDeathLink(); link >= 0) { bof4_option_set("archipelago.deathlink", link ? "true" : "false"); Bof4ApNetSetDeathLink(link); }
        say(5000, "Archipelago: connected as %s%s", our_slot().c_str(), Bof4ApNetDeathLink() ? ". DeathLink is on" : "");
        if (s_wrong_room) say(9000, "Archipelago: the server has a new room. Restart the game to play in it");
        s_quiet = true;
        for (Place &p : our_places()) p.sent = false;
    } else if (state == kBof4ApNet_Refused) say(9000, "Archipelago: %s", refusal(text).c_str());
    else if (last == kBof4ApNet_Connected) say(5000, "Archipelago: connection lost, trying again");
    last = state;
}

/* ---- the start. This runs before main(): see bof4_rando_start(). */
std::filesystem::path in_folder(const std::string &name) { return std::filesystem::u8path(std::string(bof4_folder()) + name); }
std::string clean(const std::string &s) {
    std::string out;
    for (const char c : s) out += std::isalnum((unsigned char)c) || c == '-' || c == '_' ? c : '_';
    return out.substr(0, 60);
}
std::string first_line(const std::filesystem::path &path) {
    std::string line;
    std::ifstream in(path);
    std::getline(in, line);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    return line;
}
void write_line(const std::filesystem::path &path, const std::string &line) { std::ofstream(path, std::ios::binary) << line << "\n"; }
/* What this slot knows of its rooms: "last", the room it played in last, and "offline", the room that took over the saves made
 * before any server had answered. They stay in the folder they are in, ap/offline-<slot>. */
std::filesystem::path room_note(const char *what) { return in_folder(std::string("saves/ap/") + what + "-" + clean(our_slot()) + ".txt"); }
void first_room(const std::string &room) { write_line(room_note("last"), room); write_line(room_note("offline"), room); }

/* archipelago.key beside bof4.ini, written by the launcher: base64 of what Windows encrypted for this user. Elsewhere there is no such
 * thing, and it is base64 of the text: not readable at a glance, no more. Read once, and wiped after. */
void read_password(char *out, size_t size) {
    static const char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string raw, text = first_line(in_folder("archipelago.key"));
    unsigned bits = 0, have = 0;
    out[0] = 0;
    for (const char c : text) {
        const char *at = std::strchr(k, c);
        if (!at) break;
        bits = bits << 6 | (unsigned)(at - k);
        if ((have += 6) >= 8) { have -= 8; raw += (char)(bits >> have & 0xFF); }
    }
#ifdef _WIN32
    DATA_BLOB in = {(DWORD)raw.size(), (BYTE *)raw.data()}, plain = {0, nullptr};
    if (raw.empty()) return;
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &plain)) {
        std::fprintf(stderr, "[ap] the stored password cannot be read (saved by another Windows user?)\n");
        return;
    }
    if (plain.cbData < size) { std::memcpy(out, plain.pbData, plain.cbData); out[plain.cbData] = 0; }
    SecureZeroMemory(plain.pbData, plain.cbData);
    LocalFree(plain.pbData);
#else
    std::snprintf(out, size, "%s", raw.c_str());
    if (!raw.empty()) SecureZeroMemory(&raw[0], raw.size());
#endif
}

struct Register {
    Register() {
        func_override_add_guarded("bof4.ap.name", kGetName, get_name, kGetNameIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.ap.story", kAddKey, add_key, kAddKeyIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.ap.shown", kHasKey, has_key, kHasKeyIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.ap.way", kBit, test_bit, kBitIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.ap.ask", kAsk, ask, kAskIs, 4, FO_CREDIT_SELF);
    }
} s_register;

/* The goal is the end of the story, either of the two: the credits. The save that the good one offers knows of it. */
void goal() {
    if (s_goal || s_wrong_room) return;
    const bool playing = r16(kBlock) == kMagic;
    if (r16(kMode) == FIELD && r16(kMap) == kCredits && playing) w16(kDone, 1);
    if (!playing || !r16(kDone)) return;
    s_goal = true;
    Bof4ApNetGoal();
    say(9000, "Your goal is complete");
}

}  // namespace

bool bof4_ap_on() { return s_on; }
void bof4_ap_off() {
    s_on = false;
    s_off = "Off: the game could not switch to the saves of this room.";
    Bof4ApNetStop();
}

std::string bof4_ap_start() {
    if (bof4_ini_row("archipelago.enabled") != "true") return "";
    our_slot() = bof4_ini_row("archipelago.slot");
    if (our_slot().empty() || bof4_hack_blocks(bof4_option_find("archipelago.enabled"))) { std::fprintf(stderr, "[ap] off: %s\n", our_slot().empty() ? "no slot name" : "not with this hack"); return ""; }
    for (const Bof4Place &p : bof4_rando_places()) our_places().push_back({p.hidden ? HIDDEN : CHEST, p.number});
    for (const Key &k : kKeys) our_places().push_back({KEY, k.id});
    std::vector<int64_t> ids;
    for (const Place &p : our_places()) ids.push_back(id_of(p));

    Bof4ApNetConfig net{};
    std::error_code error;
    std::filesystem::create_directories(in_folder("saves/ap"), error);
    const auto uuid = in_folder("saves/ap/uuid.txt"), last = room_note("last");
    if (first_line(uuid).empty()) {
        std::random_device device;
        std::string made;
        for (int i = 0; i < 32; ++i) made += "0123456789abcdef"[device() & 15];
        write_line(uuid, made);
    }
    std::snprintf(net.uuid, sizeof net.uuid, "%s", first_line(uuid).c_str());
    std::snprintf(net.host, sizeof net.host, "%s", bof4_ini_row("archipelago.server").c_str());
    std::snprintf(net.slot, sizeof net.slot, "%s", our_slot().c_str());
    std::snprintf(net.game, sizeof net.game, "%s", kApGame);
    net.port = 38281;
    net.version[1] = 6; net.version[2] = 8;
    net.deathlink = bof4_ini_row("archipelago.deathlink") == "true";
    read_password(net.password, sizeof net.password);
    Bof4ApNetSetScoutList(ids.data(), (int)ids.size());
    Bof4ApNetStart(&net);
    SecureZeroMemory(net.password, sizeof net.password);

    /* The save folder belongs to the room. Without an answer the last room of this slot goes on. */
    char seed[96] = "";
    std::string room;
    if (Bof4ApNetWaitRoom(5000, seed, sizeof seed) && seed[0]) {
        room = seed;
        if (first_line(last).empty() && std::filesystem::exists(in_folder("saves/ap/offline-" + clean(our_slot())), error)) first_room(room);
        else write_line(last, room);
    } else {
        room = first_line(last);
        std::fprintf(stderr, "[ap] no answer from the server yet: %s\n", room.empty() ? "a room without a name" : "going on with the last room");
    }
    if (!room.empty()) s_room = sum(room);
    s_on = true;
    const bool offline = room.empty() || first_line(room_note("offline")) == room;
    const std::string folder = "ap/" + clean(offline ? "offline" : room) + "-" + clean(our_slot());
    std::fprintf(stderr, "[ap] %d places, saves in %s\n", (int)our_places().size(), folder.c_str());
    return folder;
}

bool bof4_ap_place(bool hidden, int number) {
    if (!s_on) return false;
    const Kind kind = hidden ? HIDDEN : CHEST;
    for (const Place &p : our_places()) if (p.kind == kind && p.number == number) return in_room(kind, number);
    return false;
}
int bof4_ap_open(CPUState *cpu, bool hidden, int number, uint32_t amount) {
    w8(amount, (uint32_t)show_name(hidden ? HIDDEN : CHEST, number));
    s_here = true;
    func_override_call_original(cpu);
    s_here = false;
    return 1;
}
bool bof4_ap_keeps(CPUState *cpu) {
    if (!s_here) return false;
    cpu->gpr[2] = 0;                                   /* as if it had found room */
    return true;
}

bool bof4_ap_fallen() { return s_on && s_death == 2; }

void bof4_ap_step() {
    if (!s_on) return;
    connection();
    hints();
    deaths();
    goal();
    if (!r16(kMode) && r16(kBlock) == kMagic && !r32(kClock)) {       /* a new game, not a loaded one: not with the last one's numbers */
        w16(kBlock, 0);
        s_quiet = true;
        for (Place &p : our_places()) p.sent = false;
    }
}
void bof4_ap_field() {
    static int wait = 0;
    if (r16(kMap) != s_shut) s_shut = -1;
    if (!s_on || s_wrong_room || !walking() || !save_ready()) return;
    if (++wait % 15 == 0) scan();
    deliver();
}
std::vector<Bof4GuideRow> bof4_ap_rows() {
    std::vector<Bof4GuideRow> rows;
    char text[160];
    std::snprintf(text, sizeof text, "%s", s_off);
    if (s_on && Bof4ApNetStatus(text, sizeof text) == kBof4ApNet_Refused) std::snprintf(text, sizeof text, "%s", refusal(text).c_str());
    rows.push_back({"Now", text, "Server and slot name are set in the launcher."});
    if (s_on) {
        int places = 0, all = 0;
        for (const Place &p : our_places()) if (in_room(p.kind, p.number)) { ++all; places += found(p); }
        const int came = Bof4ApNetReceivedCount();
        rows.push_back({"Items taken", std::to_string(std::min(taken(), came)) + " of " + std::to_string(came), "They come one at a time while you can walk."});
        rows.push_back({"Places searched", std::to_string(places) + " of " + std::to_string(all), "Chests, hiding places and story items."});
    }
    return rows;
}
