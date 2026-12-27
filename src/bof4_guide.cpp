/* The Guide. Everything it says about the player is read from the game that is running. The numbers a master or a dragon asks
 * for are the ones in the game's own code: the masters' share is in every map with a master (800F8800, rewards 800F9684, what
 * each one checks in the map's part), the dragons' marks at 801E4EEC in the battle's part. The words are ours. Where things lie
 * was looked up in the players' guides named in README.md and compared with the game. */
#include "bof4_guide.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <vector>

#include "bof4_chests.h"
#include "bof4_give.h"
#include "bof4_map.h"
#include "bof4_options.h"
#include "bof4_rando.h"
#include "host_osd.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kGame = 0x8011A94C, kRecord = 0x98;         /* the saved game begins with seven characters: +8 number, +0xA level, +0x84 the master */
constexpr uint32_t kMode = 0x80114850, kHours = 0x8011AD90, kBags = 0x8011AD98, kKeyItems = 0x8011B598;
constexpr uint32_t kSpecies = 0x8011B61C, kFights = 0x8011B67C, kHits = 0x8011B694, kMet = 0x8011B6A0, kStage = kGame + 0xD55;
constexpr uint32_t kBall = 0x8011B6E4, kHelpers = 0x8011B72C, kCombo = 0x8011B734, kBlow = 0x8011B760, kPoints = 0x8011B764;
constexpr uint32_t kStory = 0x8011B7D0, kRyu = 0x8011B8D8, kFou = 0x8011B8FC, kFish = 0x8011B95C, kRaces = 0x8011B9AC, kFaeries = 0x8011B9FC;
constexpr uint32_t kNames = 0x80021800;                        /* names by kind and number: see 80193704 */
constexpr uint32_t kParty = 0x8011AD88, kSkills = 0x8011B5C8, kLearned = 0x2E;         /* who walks along; a bit for each skill from 84 on; where a character keeps eight of them */
constexpr uint32_t kFile = 0x8011C998, kDoing = 0x80114870, kBusy = 0x801172AA;
constexpr int kLogo = 571, kTitle = 572;               /* the files of the logo and the title screen */
constexpr int kField = 2, kSkill = 4, kAccessory = 3, kFirstSkill = 84;

enum List { FIRST, DRAGONS, HELPERS, MASTERS, GAMES, CLOSING, CHESTS, PLACES = kGuidePlaces, LESSON = 100 };       /* LESSON and the master: who learns it */

int byte(uint32_t at) { return psx_mod_read_byte(at); }
int half(uint32_t at) { return psx_mod_read_half(at); }
int word(uint32_t at) { return (int)psx_mod_read_word(at); }
bool bit(uint32_t at, int n) { return byte(at + n / 8) >> (n % 8) & 1; }
bool story(int area, int n) { return psx_mod_read_word(kStory + 4 * (uint32_t)area) >> n & 1; }
bool running() { const int level = byte(kGame + 0xA); return level > 0 && level < 100; }

std::string number(int n) {                                    /* 12,531 */
    std::string s = std::to_string(n);
    for (int at = (int)s.size() - 3; at > 0; at -= 3) s.insert((size_t)at, ",");
    return s;
}
std::string of(int n, int all) { return std::to_string(n) + " of " + std::to_string(all); }
std::string read(uint32_t at) {
    std::string s;
    for (int i = 0; i < 24; ++i) {
        const int c = byte(at + (uint32_t)i);
        if (!c) break;
        if (c >= 32 && c < 127) s += (char)c;
    }
    return s;
}
std::string name(int kind, int id) {
    const uint32_t list = kNames + psx_mod_read_word(kNames + 4 * (uint32_t)kind);
    return list >> 24 != 0x80 ? "" : read(list + psx_mod_read_half(list + 2 * (uint32_t)id));
}

/* ---- dragons ---- */
struct Dragon { const char *name, *grown, *where; uint32_t at; };
constexpr Dragon kDragons[] = {
    {"Aura", nullptr, "Ryu. Comes with the story, early on.", kRyu},
    {"Kaiser", nullptr, "Ryu. Comes with the story.", kRyu + 6},
    {"Wyvern", "Weyr", "Ryu. The red crystal lies out in the open on Mt. Giga, south of Shikk.", kRyu + 12},
    {"Myrmidon", "Knight", "Ryu. The \"?\" right beside the Tomb, at the edge of the burnt woods. Fou-Lu walked there. Bushes hide the crystal.", kRyu + 18},
    {"Behemoth", "Mammoth", "Ryu. The \"?\" on the Sand Flats, between Pabpab and Saldine.", kRyu + 24},
    {"Mutant", "Punk", "Ryu. At the bottom of the ruins of En Jhou. Someone in Koshka tells of them. Bring Ershin: a cracked wall on the first floor has to go. "
                       "Do not trade the Flawed Gem away, or this dragon is lost.", kRyu + 30},
    {"Astral", nullptr, "Fou-Lu. He can do it from the start.", kFou},
    {"Tyrant", nullptr, "Fou-Lu. Comes with the story.", kFou + 6},
    {"Serpent", "Peist", "Fou-Lu. The blue crystal that blocks his way in the Sanctum. He cannot pass without it.", kFou + 12},
};
constexpr int kMarks[] = {10000, 20000, 35000, 50000};
constexpr int kStardrop[] = {30000, 38000, 46000, 54000, 62000};

int grown() { int n = 0; for (int i = 2; i < 6; ++i) n += byte(kRyu + 6 * (uint32_t)i) >> 7; return n; }
int earned() { int n = 0; for (const int mark : kMarks) n += word(kPoints) >= mark; return n; }

std::vector<Bof4GuideRow> dragons() {
    std::vector<Bof4GuideRow> rows;
    const int points = word(kPoints), may = earned() - grown();
    for (const Dragon &d : kDragons) {
        const int is = byte(d.at);
        std::string help = d.where;
        if (is && d.grown && !(is & 0x80)) help = may > 0 ? "Take this form in a battle and it grows into " + std::string(d.grown) + ", for good."
                                                          : "Grows into " + std::string(d.grown) + " with more game points: see the first page of the guide.";
        else if (is) help = "Yours.";
        if (is && d.at == kRyu + 30) {
            int hits = 1;
            for (const int mark : kStardrop) hits += points >= mark;
            help += " Its Stardrop strikes " + std::to_string(hits) + (hits == 1 ? " time" : " times") + (hits < 6 ? ", once more at " + number(kStardrop[hits - 1]) + " points." : ", the most there is.");
        }
        rows.push_back({is & 0x80 ? d.grown : d.name, !is ? "" : is & 0x80 ? "yours, grown" : d.grown && may > 0 ? "ready to grow" : "yours", help});
    }
    return rows;
}

struct Helper { const char *name, *where; int bit; };          /* +0 have, +1 can be called; the spell is number 67 and on */
constexpr Helper kHelpers7[] = {
    {"Mud Dragon", "The \"?\" north of the Dam, on the cliff. He helps once the Abbess of Chek has told what Ryu is.", 1},
    {"Wind Dragon", "Comes with the story.", 3},
    {"Grass Dragon", "Speak with Tarhn in her house at the Golden Plains. Then ride east to the giant rock, wait for the shining bird and follow it.", 2},
    {"Sand Dragon", "On the sandflier's way between Shyde and Shikk: hit the mound at full speed and jump into the part that is cut off.", 0},
    {"Tree Dragon", "Look around at the \"?\" between Shikk and the checkpoint and leave by the side path, until a new \"?\" shows on the map.", 6},
    {"Sea Dragon", "In the boat, by rowing only: from Shikk nearly straight north, or from Lyp to the northwest. Explore where rocks stand in the water.", 4},
    {"Rock Dragon", "Talk about dragons with the man at the river south of Chiqua. Then a \"?\" shows near Pauk. Cray pushes the crates there.", 5},
};
std::vector<Bof4GuideRow> helpers() {
    std::vector<Bof4GuideRow> rows;
    const int have = half(kHelpers);
    for (const Helper &h : kHelpers7) {
        const bool yours = have >> 2 * h.bit & 1, rested = have >> 2 * h.bit & 2;
        rows.push_back({h.name, yours ? rested ? "ready" : "rests" : "",
            yours ? "Helps with " + name(kSkill, 67 + h.bit) + (rested ? "." : ". Sleep at an inn and it can be called again.") : h.where});
    }
    return rows;
}

/* ---- masters ---- */
struct Master { const char *name, *where, *asks, *what; int need[4]; int kind, gives[4]; };
constexpr Master kMasters[] = {
    {"Rwolf", "In Kurok.", "Teaches at once.", "hits in one combo", {5, 10, 15, 20}, kSkill, {0x99, 0x9B, 0x59, 0x9F}},
    {"Momo", "In the windmill of Wyndia.", "Teaches at once.", "hours played", {25, 30, 40, 50}, kSkill, {0x80, 0x81, 0x7F, 0x8D}},
    {"Kryrik", "On the ship in Shikk.", "Wants to have seen a combo of 25 hits.", "hits in one combo", {30, 40, 50, 70}, kSkill, {0x5C, 0x82, 0x83, 0x57}},
    {"Abbess", "In Chek.", "Wants one of the dragons that help to stand by you. The Wind Dragon does not count.", "kinds of enemies met", {70, 85, 100}, kSkill, {0x69, 0x71, 0x6E}},
    {"Njomo", "In the house at the \"?\" north of Ahm Fen.", "Wants a village of faeries.", "faeries in the village", {8, 12, 16, 20}, kSkill, {0x93, 0x91, 0x92, 0x94}},
    {"Gyosil", "At the docks of Lyp.", "Wants 3,000 fishing points.", "fishing points", {4000, 6000, 9500}, kAccessory, {0x1C, 0x3B, 0x3C}},
    {"Stoll", "In the thieves' hideout.", "Takes all the zenny you carry: spend it first.", "different things in the bags", {80, 120}, kSkill, {0x78, 0x8B}},
    {"Una", "In Worent.", "Beat Kahn there, then say you are sorry. Wants a combo of 1,000 damage.", "damage in one combo", {1500, 3000, 10000}, kSkill, {0x79, 0x58, 0x5A}},
    {"Bunyan", "In the hut south of Kwanso.", "Wants you to have met the other eleven.", "damage in one blow", {3000, 5000, 8000, 12000}, kSkill, {0x89, 0x6B, 0x56, 0x6F}},
    {"Lyta", "In the orphanage of Synesta.", "Wants someone to study with Gyosil.", "Ryu's level", {20, 25, 30, 35}, kSkill, {0x6C, 0x88, 0x6A, 0x77}},
    {"Kahn", "At the \"?\" north of the Sand Flats.", "Teaches at once.", "battles fought", {300, 400, 500, 600}, kSkill, {0x68, 0x70, 0x9D, 0x9E}},
    {"Marlok", "In Synesta.", "Wants to see the Tin Ball. Trade it for better ones. The trade in Ludia is open only until you go into the castle.",
     "the ball", {6, 8, 10}, kSkill, {0x7B, 0x7A, 0x96}},
};
constexpr int kMasterCount = (int)std::size(kMasters);
const char *ball(int n) {
    static const char *const names[] = {"Tin", "Copper", "Silver", "Electrum", "Gold", "Platinum"};
    return n < 5 ? "none yet" : names[n > 10 ? 5 : n - 5];
}

int have(int master) {
    int n = 0;
    switch (master) {
    case 1: case 3: return byte(kHits);
    case 2: return word(kHours);
    case 4: for (uint32_t i = 0; i < 8; ++i) for (uint32_t w = psx_mod_read_word(kSpecies + 4 * i); w; w &= w - 1) ++n; return n;
    case 5: for (uint32_t i = 0; i < 20; ++i) n += byte(kFaeries + 0x28 * i) != 0; return n;
    case 6: for (uint32_t i = 0; i < 30; ++i) n += half(kFish + 2 * i); return n;
    case 7: for (uint32_t i = 0; i < 4 * 0x80; ++i) n += byte(kBags + 2 * i) && byte(kBags + 2 * i + 1); return n;
    case 8: return word(kCombo);
    case 9: return word(kBlow);
    case 10: return half(kGame + 0xA);
    case 11: return word(kFights);
    default: return byte(kBall);
    }
}
int gift(int master, int at) { const Master &m = kMasters[master - 1]; return m.kind == kSkill ? bof4_rando_lesson(m.gives[at]) : m.gives[at]; }
/* The next lesson, -1: there is none. As the game does it, one is left out when the party knows it already. */
int lesson(int master) {
    const Master &m = kMasters[master - 1];
    for (int at = byte(kStage + (uint32_t)master); at < 4 && m.gives[at]; ++at)
        if (m.kind != kSkill || !bit(kSkills, gift(master, at) - kFirstSkill)) return at;
    return -1;
}
int next(int master) {                  /* what the next lesson asks for, 0: there is none */
    const int at = lesson(master);
    return at < 0 ? 0 : kMasters[master - 1].need[at];
}
std::string shown(int master, int n) { return master == 12 ? ball(n) : number(n); }
std::string pupils(int master) {
    std::string s;
    for (uint32_t i = 0; i < 7; ++i)
        if (byte(kGame + kRecord * i + 0x84) == master) s += (s.empty() ? "" : ", ") + read(kGame + kRecord * i);
    return s;
}

bool ready(int master) {
    const int want = next(master);
    return want && have(master) >= want && bit(kMet, master) && !pupils(master).empty();
}

/* ---- lessons without the walk (comfort.masters): what the master's talk and the screen after it do ---- */
bool from_here() { return bof4_option_index("comfort.masters") > 0; }
int places(uint32_t who) {              /* free ones among the eight for skills that were learned */
    int n = 0;
    for (uint32_t i = 0; i < 8; ++i) n += !byte(kGame + kRecord * who + kLearned + i);
    return n;
}
std::vector<Bof4GuideRow> learners(int master) {
    std::vector<Bof4GuideRow> rows;
    if (master < 1 || master > kMasterCount || !ready(master)) return rows;
    const Master &m = kMasters[master - 1];
    const std::string what = name(m.kind, gift(master, lesson(master)));
    const bool now = bof4_give_ready();
    const char *later = "Works while the party walks around, not in fights, scenes or shops.";
    if (m.kind != kSkill) { rows.push_back({"Take " + what, "", now ? std::string(m.name) + " gives it to you for what you have done." : later, now, -16 * master}); return rows; }
    bool any = false;
    for (uint32_t i = 0; i < 6; ++i) {
        const uint32_t who = byte(kParty + i);
        if (who > 6 || !byte(kGame + kRecord * who)) continue;
        const int free = places(who);
        any |= free > 0;
        rows.push_back({read(kGame + kRecord * who), std::to_string(8 - free) + " of 8", !free ? "Knows eight things already. The master can put a new one in place of an old one." : now ? "Learns " + what + "." : later, now && free, -(16 * master + 1 + (int)who)});
    }
    if (!any) rows.push_back({"Nobody yet", "", now ? "The party knows " + what + " then. Who uses it is chosen under Skills at a camp, for one Aurum." : later, now, -16 * master});
    return rows;
}
std::string learn(int master, int who) {               /* who: -1 nobody */
    if (master < 1 || master > kMasterCount || !from_here() || !ready(master) || !bof4_give_ready()) return "Not now.";
    const Master &m = kMasters[master - 1];
    const int at = lesson(master), what = gift(master, at);
    std::string said = name(m.kind, what);
    if (m.kind != kSkill) {
        if (!bof4_bag_add(false, m.kind, what, 1)) return "The bag is full.";
        said += " is in your bag now.";
    } else {
        const uint32_t skill = (uint32_t)(what - kFirstSkill), known = kSkills + skill / 8;
        if (who >= 0) {
            uint32_t place = kGame + kRecord * (uint32_t)who + kLearned;
            const uint32_t end = place + 8;
            while (place < end && byte(place)) ++place;
            if (place == end) return "No place is free.";
            psx_mod_write_byte(place, (uint8_t)what);
            said = read(kGame + kRecord * (uint32_t)who) + " learned " + said + ".";
        } else said = "The party knows " + said + " now.";
        psx_mod_write_byte(known, (uint8_t)(byte(known) | 1u << skill % 8));
    }
    psx_mod_write_byte(kStage + (uint32_t)master, (uint8_t)(at + 1));
    if (lesson(master) < 0) psx_mod_write_byte(kStage + (uint32_t)master, 0xFF);
    return said;
}

std::vector<Bof4GuideRow> masters() {
    std::vector<Bof4GuideRow> rows;
    for (int n = 1; n <= kMasterCount; ++n) {
        const Master &m = kMasters[n - 1];
        const int want = next(n), now = have(n);
        const std::string who = pupils(n);
        std::string help = m.where, value;
        help += bit(kMet, n) ? who.empty() ? " Nobody studies there." : " " + who + (who.find(',') == std::string::npos ? " studies" : " study") + " there." : std::string(" ") + m.asks;
        help += std::string(" Asks for ") + m.what + ":";
        for (int i = 0; i < 4 && m.need[i]; ++i) help += (i ? ", " : " ") + shown(n, m.need[i]) + " (" + name(m.kind, gift(n, i)) + ")";
        help += ".";
        const bool here = from_here() && ready(n);
        if (here) help += " Press to learn it now.";
        if (!want) value = "all learned";
        else if (here) value = "learn now";
        else if (n == 12) value = std::string(ball(now)) + (now >= want ? ", go there" : "");
        else value = ready(n) ? "go there" : number(now) + " of " + number(want);
        rows.push_back({m.name, value, help, true, here ? LESSON + n : 0});
    }
    return rows;
}

/* ---- games within the game ---- */
struct Small { const char *name, *most, *how; };
constexpr Small kGames[] = {
    {"Sarai: the tavern", "1,000", "Win with fewer than eight drinks. The same drink twice in a row costs you: take two by turns."},
    {"Sarai: the broker", "1,000", "He knows what he wants for it: 123 zenny. The first offer has to be right."},
    {"The Dam: the wheel", "1,500", "Turn the direction buttons in a circle each time it wants a push, evenly, until it cannot go faster. Then pull the switch."},
    {"Wharf: the storeroom", "5,300", "Jars to the north end, barrels to the south end, old barrels out of the way. Under two minutes brings the most."},
    {"Wharf: the crane", "7,000", "Every crate onto a marked square, and quickly. You can come back, for a tenth."},
    {"Pabpab: the herbs", "2,000", "Once, when the village needs help."},
    {"Mt. Ryft: the raft", "4,800", "Collect the floating bags, and above all do not lose pieces of the raft. You can come back, for a tenth."},
    {"Pauk: the chickens", "6,900", "West of Pauk. Chase the white ones in first: the game ends with the brown one, Tak. All twenty bring the most. Later it is pigs, for a tenth."},
    {"Shikk: the contest on the mast", "5,000", "Jump on Iggy's head, land behind him and push him off from there: 1,000, and 3,000 more within ten seconds. Every push pays 100, every jump on his head 50."},
    {"The sandflier's races", "10,000", "On each of the six ways: 6,000 for speed and 4,000 for jumps. A better run pays what it is better by, so you can try as often as you like."},
};
std::vector<Bof4GuideRow> games() {
    std::vector<Bof4GuideRow> rows;
    for (const Small &g : kGames) rows.push_back({g.name, std::string("up to ") + g.most, g.how});
    std::string best;
    for (uint32_t i = 0; i < 6; ++i) best += (i ? ", " : " Your best: ") + number(half(kRaces + 2 * i));
    rows.back().help += best + ".";
    rows.push_back({"Hitting people", "-1", "With Ryu's, Ershin's or Ursula's strike in a town. Each hit takes one point."});
    return rows;
}

/* ---- what is gone later ---- */
bool key_item(int id) {
    for (uint32_t i = 0; i < 0x40; ++i) if (byte(kKeyItems + 2 * i) == id && byte(kKeyItems + 2 * i + 1)) return true;
    return false;
}
std::vector<Bof4GuideRow> closing() {
    std::vector<Bof4GuideRow> rows;
    if (story(1, 1) && !story(1, 9)) rows.push_back({"The chests in the Dam", "now", "Open them before you give the key back. The Dam closes after that."});
    if (byte(kBall) >= 5 && byte(kBall) < 10 && !story(8, 14))
        rows.push_back({"The trade in Ludia", "later", "A man outside the buildings there trades your ball for a better one, by day or by night. Find him before you go into the castle."});
    return rows;
}

/* ---- chests ---- */
struct Place { const char *name; std::vector<int> chests; };   /* by the way in from the world map; tools/robot/chests.py lists them */
const std::vector<Place> kPlaces = {
    {"Chamba", {0, 2, 3, 4}},
    {"Cliff", {1}},
    {"North Chamba", {5}},
    {"Valley", {6, 7, 8}},
    {"Kyria and its cave", {9, 18, 20}},
    {"Woods", {10, 11, 12, 16, 17}},
    {"Dam", {13, 14, 15}},
    {"Synesta", {19, 25}},
    {"Kurok", {21}},
    {"Wychwood", {22, 23}},
    {"Worent", {24}},
    {"Wharf", {26}},
    {"West Gate", {27}},
    {"Aqueduct", {28, 29}},
    {"Mt. Glom", {30, 31, 32, 33, 66}},
    {"Kyoin", {34, 35}},
    {"Kasq Woods", {37, 38, 39, 40, 137}},
    {"Ahm Fen", {41, 42, 43}},
    {"Shrine", {44, 45, 46, 47}},
    {"Wyndia", {48, 49, 50, 51, 52, 53}},
    {"Pung'tap and the tower", {54, 55, 56, 57}},
    {"Islands of the open sea", {58, 59, 60, 61, 62, 63}},
    {"En Jhou", {64, 65, 103, 104, 105}},
    {"Mt. Yogy", {67, 68, 69, 70}},
    {"Sanctum", {71}},
    {"Ice Peak", {72, 73, 74, 75}},
    {"A spot near Chek", {76, 77}},
    {"Shan River", {78, 106, 107, 108}},
    {"Sinchon", {79, 80, 81, 82}},
    {"Mt. Ryft", {83, 84}},
    {"Mt. Giga", {85, 86}},
    {"Fane", {88, 89, 90}},
    {"Checkpoint", {91}},
    {"The wreck at sea", {92, 93, 94, 95}},
    {"Jungle", {96, 97, 98}},
    {"Sand Flats", {99, 100, 101}},
    {"Saldine", {102, 167}},
    {"River", {109, 110, 111}},
    {"Tomb and the woods there", {112, 113, 114, 159, 160, 161, 162, 163}},
    {"Hut", {115}},
    {"Kwanso", {116, 117, 118}},
    {"Soma", {119, 120, 121}},
    {"Astana", {122, 123, 124, 125, 126, 127, 128}},
    {"Chedo", {129, 130, 131, 132, 133}},
    {"Chek and its dreams", {135, 139, 157, 158, 170}},
    {"Ludia", {140, 168}},
    {"Castle", {141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156}},
    {"Mukto", {164, 165, 166, 171}},
    {"A spot near the Valley", {169}},
};
int opened(const Place &p) { int n = 0; for (const int c : p.chests) n += bof4_chest_opened(c); return n; }
std::vector<Bof4GuideRow> chests() {
    std::vector<Bof4GuideRow> rows;
    for (int done = 0; done < 2; ++done)                       /* where something is left comes first */
        for (const Place &p : kPlaces)
            if (const int n = opened(p), all = (int)p.chests.size(); (n == all) == (done == 1)) rows.push_back({p.name, of(n, all), done ? "Nothing left here." : "Some places close later in the story, and a few chests are only there for a while."});
    return rows;
}

/* ---- where the party has been (bof4_map.cpp) ---- */
std::vector<Bof4GuideRow> places_seen() {
    std::vector<Bof4GuideRow> rows;
    for (const auto &[name, place] : bof4_map_places()) rows.push_back({name, "", "Shows its map.", true, kGuidePlace + place});
    return rows;
}

/* ---- where the story goes on ---- */
struct Step { int area, bit; const char *hint; };
constexpr Step kSteps[] = {
#include "bof4_guide_steps.inc"
};
/* The step after the last one that is done. Not the first open one: some bits of the story are cleared again, or never set. */
std::string next_step() {
    size_t at = 0;
    for (size_t i = 0; i < std::size(kSteps); ++i) if (story(kSteps[i].area, kSteps[i].bit)) at = i + 1;
    for (; at < std::size(kSteps); ++at) if (kSteps[at].hint) return kSteps[at].hint;
    return "Only the end is left. Masters, dragons and fish wait for as long as you do not go there.";
}
/* ---- a word when something is ready ---- */
unsigned s_seen = 0;
int s_on = 0, s_clock = 0, s_marks = -1;
uint32_t s_ready = ~0u;

/* For tests: "bof4.guide" or "bof4.guide 1" answers with a list as text. */
int command(const char *args, char *out, int cap) {
    std::string all;
    for (const Bof4GuideRow &r : bof4_guide_rows(args ? std::atoi(args) : 0)) all += r.label + " [" + r.value + "] " + r.help + " / ";
    std::snprintf(out, (size_t)cap, "%s", all.c_str());
    return 0;
}
struct Register {
    Register() { psx_mod_register_command("bof4.guide", command); }
} s_register;

}  // namespace

bool bof4_guide_on() { return bof4_option_index("game.guide") > 0 || from_here(); }
int bof4_guide_before(int list) { return list > LESSON ? MASTERS : FIRST; }
std::string bof4_guide_do(int what) { return learn(-what / 16, -what % 16 - 1); }

/* What to do next as a message, once the party has walked freely for a moment after a game was started or loaded. */
void bof4_guide_wait() {
    static int quiet = 0;
    static bool told = false;
    const int file = half(kFile);
    if (!half(kMode) || file == kLogo || file == kTitle) { told = false; quiet = 0; return; }
    if (told) return;
    if (half(kMode) != kField || byte(kDoing) || byte(kBusy) & 0x40 || !running()) { quiet = 0; return; }
    if (++quiet < 90) return;
    told = true;
    if (bof4_option_index("game.guide") == 2) host_osd_push(next_step().c_str(), 9000);
}

void bof4_guide_step() {
    if (s_seen != bof4_options_generation) { s_seen = bof4_options_generation; s_on = bof4_option_index("game.guide") == 2; }
    if (!s_on || ++s_clock % 60) return;
    if (half(kMode) != kField || !running()) return;
    uint32_t news = 0;
    for (int n = 1; n <= kMasterCount; ++n)
        if (ready(n)) news |= 1u << n;
    const int marks = earned();
    if (s_ready != ~0u)                                        /* what was ready when the game was loaded is no news */
        for (int n = 1; n <= kMasterCount; ++n)
            if ((news & ~s_ready) >> n & 1) host_osd_push((std::string(kMasters[n - 1].name) + " has something new to teach.").c_str(), 6000);
    if (s_marks >= 0 && marks > s_marks) host_osd_push((number(kMarks[marks - 1]) + " game points: one more dragon can grow.").c_str(), 6000);
    s_ready = news;
    s_marks = marks;
}

std::vector<Bof4GuideRow> bof4_guide_rows(int list) {
    std::vector<Bof4GuideRow> rows;
    if (!running()) { rows.push_back({"Not now", "", "Start or load a game first.", false}); return rows; }
    switch (list) {
    case DRAGONS: return dragons();
    case HELPERS: return helpers();
    case MASTERS: return masters();
    case GAMES: return games();
    case CLOSING: return closing();
    case CHESTS: return chests();
    case PLACES: return places_seen();
    default: if (list > LESSON) return learners(list - LESSON); break;
    }
    int forms = 0, help = 0, met = 0;
    for (const Dragon &d : kDragons) forms += byte(d.at) != 0;
    for (const Helper &h : kHelpers7) help += half(kHelpers) >> 2 * h.bit & 1;
    for (int n = 1; n <= kMasterCount; ++n) met += bit(kMet, n);
    const int points = word(kPoints), marks = earned(), may = marks - grown();
    rows.push_back({"What to do next", "", next_step()});
    std::string how = "Small games bring them. At 10,000, 20,000, 35,000 and 50,000 one of Ryu's dragons from the crystals can grow, for good.";
    if (may > 0) how += may == 1 ? " One can grow now: take its form in a battle." : " " + std::to_string(may) + " can grow now: take their form in a battle.";
    else if (marks < 4) how += " " + number(kMarks[marks] - points) + " to go to the next.";
    rows.push_back({"Game points", number(points), how});
    if (const auto soon = closing(); !soon.empty()) rows.push_back({"Before it is gone", std::to_string(soon.size()), "Things you can lose for good at this point of the story.", true, CLOSING});
    rows.push_back({"Where the points are", "", "The small games, and how to get the most out of each.", true, GAMES});
    rows.push_back({"Dragon forms", of(forms, (int)std::size(kDragons)), "What Ryu and Fou-Lu can turn into, and where the crystals lie.", true, DRAGONS});
    rows.push_back({"Dragons that help", of(help, (int)std::size(kHelpers7)), "The old dragons of the land. Each one helps once in battle, and again after a night at an inn.", true, HELPERS});
    rows.push_back({"Masters", of(met, kMasterCount), "Where they live, what they ask for, and how far you are.", true, MASTERS});
    int open = 0, chests = 0;
    for (const Place &p : kPlaces) open += opened(p), chests += (int)p.chests.size();
    rows.push_back({"Chests", of(open, chests), "How many you have opened in each place. The setting Chests left, on the page Comfort, tells you as you walk in.", true, CHESTS});
    if (const auto been = bof4_map_places(); bof4_map_on() && !been.empty()) rows.push_back({"Places you have been", std::to_string(been.size()), "Look at the map of any of them.", true, PLACES});
    return rows;
}
