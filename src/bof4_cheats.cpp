/* The page Cheats, beside what bof4_comfort.cpp has there: health, AP, enemies that fall at one hit, items that
 * stay, what enemies leave behind, the highest numbers in battle. All of it
 * is off as shipped, and then the game's own code runs untouched. Nothing here writes more into a save than a night at an inn
 * would.
 *
 * Which bytes hold these numbers is from the documentation of bof4-recomp. */
#include "bof4_where.h"
#include <cstdint>

#include "bof4_ap.h"
#include "bof4_options.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kMode = us(0x80114850), kPhase = us(0x8011DED4);      /* 5 is a battle; what the battle is doing, 3 is a round */
constexpr uint32_t kSaved = us(0x8011A94C), kRecord = 0x98;          /* seven characters: +0x14 HP and AP now, +0x38 the most */
constexpr uint32_t kParty = us(0x801C79B8), kMember = 0x1A4;         /* six in a battle: byte 0 bit 0 in use, +0xB0 HP, +0xB4 AP, +0xB8 AP that comes back by resting, +0xD4 and +0xD8 the most */
constexpr uint32_t kEnemies = us(0x801C6EC0), kEnemy = 0x1C8;        /* six in a battle, the same places */
constexpr uint32_t kWho = 0xA4, kHp = 0xB0, kAp = 0xB4, kResting = 0xB8, kMostHp = 0xD4, kMostAp = 0xD8;
constexpr uint32_t kStats[] = {0xDE, 0xE0, 0xE2, 0xE4, 0x102, 0x104, 0x106, 0x108};       /* power, defense, agility, wisdom: as they are now, and as they were before magic */
constexpr uint32_t kWritesBack = us(0x801CDAC0), kCopy = 0x9C;       /* the end of a battle: everyone's copy goes back over the character it was made from */
constexpr uint32_t kGive = us(0x80194AE8);                 /* puts something into the bag or takes it out: kind, which, how many */
constexpr uint32_t kUsedInMenu = behind(0x801B3510, 0x80194AE8), kUsedAtCamp = behind(0x801AB110, 0x80194AE8);     /* where it is asked to take out what was just used */
constexpr uint32_t kChosen = us(0x801D53CC), kItem = 0x13A, kPlace = 0x188;    /* an item was chosen in battle and leaves the bag at once; what it was, and its place in the bag, to give it back when the choice is taken back */
constexpr uint32_t kLeaves = us(0x801B7284), kCarries = 0x124;       /* (enemy, first or second thing): does it leave that behind; the things, +2 the chance, 7 is always */
constexpr uint32_t kSteal = us(0x801DBBB4), kStealOdds = us(0x801E526C);     /* Steal and Pilfer at one enemy; the odds for the chances 0 to 7, against 2048 after a factor of 5 or more */
constexpr uint32_t kTakeOff = us(0x801D8ECC), kHit = us(0x8011E130);     /* takes damage off somebody: +0xC whom, +0x10 the blow, whose +0xC is how much */
constexpr uint32_t kInvincible = 1000000;              /* the HP of those whom the story keeps standing; the game takes nothing off them */

struct Choice {
    const char *id;
    unsigned seen = 0;
    int at = 0;
    int now() {
        if (seen != bof4_options_generation) {
            seen = bof4_options_generation;
            at = bof4_option_index(id);
        }
        return at;
    }
};
Choice s_health{"cheats.health"}, s_ap{"cheats.ap"}, s_enemies{"cheats.enemies"}, s_items{"cheats.items"}, s_drops{"cheats.drops"}, s_stats{"cheats.stats"}, s_steal{"cheats.steal"};
enum { AFTER_BATTLES = 1, NOBODY_FALLS = 2 };

bool in_battle() { return psx_mod_read_half(kMode) == 5; }
bool used(uint32_t who) { return psx_mod_read_byte(who) & 1; }

/* A fight against somebody who cannot be beaten ends when the party falls or by the story's own rules. Health rests then. */
bool story_decides() {
    for (uint32_t i = 0, who = kEnemies; i < 6; i++, who += kEnemy)
        if (used(who) && psx_mod_read_word(who + kHp) == kInvincible) return true;
    return false;
}

int take_off(CPUState *cpu) {
    const int health = s_health.now(), enemies = s_enemies.now();
    const bool fallen = bof4_ap_fallen();              /* their last blows must not win the fight */
    if (health != NOBODY_FALLS && !enemies && !fallen) return 0;
    const uint32_t who = psx_mod_read_word(kHit + 0xC), blow = psx_mod_read_word(kHit + 0x10), was = psx_mod_read_word(who + kHp);
    const int32_t much = (int32_t)psx_mod_read_word(blow + 0xC);
    func_override_call_original(cpu);
    if (much <= 0 || !was || psx_mod_read_word(who + kHp) == was) return 1;        /* healed, already down, or spared by the game */
    if (who >= kParty && who < kParty + 6 * kMember) {
        if (health == NOBODY_FALLS && !story_decides()) psx_mod_write_word(who + kHp, psx_mod_read_word(who + kMostHp));
    } else if (fallen) {
        psx_mod_write_word(who + kHp, was);
    } else if (enemies) {
        psx_mod_write_word(who + kHp, 0);
    }
    return 1;
}

/* The numbers as the character has them outside, before a battle hands its own back. */
int real_stats(CPUState *) {
    for (uint32_t i = 0, who = kParty; i < 6; i++, who += kMember) {
        const uint8_t id = psx_mod_read_byte(who + kWho);
        if (!used(who) || id > 6) continue;
        for (const uint32_t stat : kStats)
            if (const uint16_t real = psx_mod_read_half(kSaved + id * kRecord + stat - kCopy); psx_mod_read_half(who + stat) == 999 && real < 999) psx_mod_write_half(who + stat, real);
    }
    return 0;
}

int give(CPUState *cpu) {
    if (bof4_ap_keeps(cpu)) return 1;
    const uint32_t asks = cpu->gpr[31];
    if (asks != kUsedInMenu && asks != kUsedAtCamp || !s_items.now() || (int8_t)cpu->gpr[6] != -1) return 0;
    cpu->gpr[2] = 0;                                   /* 3 would say it was the last one */
    return 1;
}

int chosen(CPUState *cpu) {
    if (!s_items.now()) return 0;
    const uint32_t menu = cpu->gpr[4];
    func_override_call_original(cpu);
    const uint32_t who = psx_mod_read_byte(menu + 0xE);
    if (who > 5) return 1;
    const uint32_t member = kParty + who * kMember, place = psx_mod_read_word(member + kPlace);
    if (place < us(0x8011AD98) || place >= us(0x8011B598)) return 1;     /* one of the first form's own choices, not from the bag */
    psx_mod_write_byte(place, (uint8_t)psx_mod_read_half(member + kItem));
    psx_mod_write_byte(place + 1, psx_mod_read_byte(place + 1) + 1);
    psx_mod_write_word(member + kPlace, 0);
    return 1;
}

int leaves(CPUState *cpu) {
    const uint32_t chance = cpu->gpr[4] + kCarries + 4 * (cpu->gpr[5] & 1) + 2;
    if (!s_drops.now()) return 0;
    const uint8_t was = psx_mod_read_byte(chance);
    psx_mod_write_byte(chance, 7);
    func_override_call_original(cpu);
    psx_mod_write_byte(chance, was);
    return 1;
}

/* What has no chance at all stays where it is. */
int steal(CPUState *cpu) {
    if (!s_steal.now()) return 0;
    uint16_t was[8];
    for (uint32_t i = 1; i < 8; i++) {
        was[i] = psx_mod_read_half(kStealOdds + 2 * i);
        psx_mod_write_half(kStealOdds + 2 * i, 2048);
    }
    func_override_call_original(cpu);
    for (uint32_t i = 1; i < 8; i++) psx_mod_write_half(kStealOdds + 2 * i, was[i]);
    return 1;
}

void fill(uint32_t now, uint32_t most, uint32_t top) {
    const uint32_t full = psx_mod_read_word(most);
    if (full && full <= top && psx_mod_read_word(now) < full) psx_mod_write_word(now, full);
}

constexpr uint32_t kTakeOffIs[] = {code(0x801D8ECC, 0, 0x3C058012), code(0x801D8ECC, 1, 0x24A4E130), code(0x801D8ECC, 2, 0x8C82000C), code(0x801D8ECC, 3, 0x3C03000F)}, kGiveIs[] = {code(0x80194AE8, 0, 0x27BDFFD0), code(0x80194AE8, 1, 0xAFB3001C), code(0x80194AE8, 2, 0x00A09821), code(0x80194AE8, 3, 0xAFB00010)},
                   kChosenIs[] = {code(0x801D53CC, 0, 0x3C028014), code(0x801D53CC, 1, 0x9042816E), code(0x801D53CC, 2, 0x27BDFFE0), code(0x801D53CC, 3, 0xAFB10014)}, kLeavesIs[] = {code(0x801B7284, 0, 0x27BDFFE0), code(0x801B7284, 1, 0x30A500FF), code(0x801B7284, 2, 0x00052880), code(0x801B7284, 3, 0x24A50124)},
                   kStealIs[] = {code(0x801DBBB4, 0, 0x27BDFFD8), code(0x801DBBB4, 1, 0xAFBF0020), code(0x801DBBB4, 2, 0xAFB3001C), code(0x801DBBB4, 3, 0xAFB20018)}, kWritesBackIs[] = {code(0x801CDAC0, 0, 0x27BDFFF8), code(0x801CDAC0, 1, 0x3C028012), code(0x801CDAC0, 2, 0x2443DED4), code(0x801CDAC0, 3, 0xAFB00000)};

struct Register {
    Register() {
        func_override_add_guarded("bof4.cheats.blow", kTakeOff, take_off, kTakeOffIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.cheats.stats", kWritesBack, real_stats, kWritesBackIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.cheats.used", kGive, give, kGiveIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.cheats.chosen", kChosen, chosen, kChosenIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.cheats.leaves", kLeaves, leaves, kLeavesIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.cheats.steal", kSteal, steal, kStealIs, 4, FO_CREDIT_SELF);
    }
} s_register;

}  // namespace

void bof4_cheats_step(void) {
    static bool fought = false, raised = false;
    const bool ap = s_ap.now(), most = s_stats.now(), standing = s_health.now() == NOBODY_FALLS, fighting = in_battle();
    const bool rest = fought && !fighting && s_health.now();     /* the battle has just been left, won or not */
    fought = fighting;
    if (raised && !most && fighting) real_stats(nullptr);        /* switched off in the middle of it */
    raised = most;
    if (!ap && !standing && !rest && !most) return;
    if (!fighting) {
        for (uint32_t who = kSaved; who < kSaved + 7 * kRecord; who += kRecord) {
            if (rest) fill(who + 0x14, who + 0x38, 9999);
            if (ap) fill(who + 0x18, who + 0x3C, 9999);
        }
        return;
    }
    if (!psx_mod_read_byte(kPhase)) return;            /* not ready yet */
    const bool heal = standing && !story_decides();
    for (uint32_t i = 0, who = kParty; i < 6; i++, who += kMember) {
        if (!used(who)) continue;
        if (heal && psx_mod_read_word(who + kHp)) fill(who + kHp, who + kMostHp, 9999);      /* so that poison never gets far */
        if (most)
            for (const uint32_t stat : kStats)
                if (psx_mod_read_half(who + stat) < 999) psx_mod_write_half(who + stat, 999);
        if (!ap) continue;
        fill(who + kAp, who + kMostAp, 9999);
        psx_mod_write_half(who + kResting, 0);
    }
}
