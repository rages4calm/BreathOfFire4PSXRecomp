/* The page Cheats, beside what bof4_comfort.cpp has there: health, AP, enemies that fall at one hit, items that stay. All of it
 * is off as shipped, and then the game's own code runs untouched. Nothing here writes more into a save than a night at an inn
 * would.
 *
 * Which bytes hold these numbers is from the documentation of bof4-recomp. */
#include <cstdint>

#include "bof4_options.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kMode = 0x80114850, kPhase = 0x8011DED4;      /* 5 is a battle; what the battle is doing, 3 is a round */
constexpr uint32_t kSaved = 0x8011A94C, kRecord = 0x98;          /* seven characters: +0x14 HP and AP now, +0x38 the most */
constexpr uint32_t kParty = 0x801C79B8, kMember = 0x1A4;         /* six in a battle: byte 0 bit 0 in use, +0xB0 HP, +0xB4 AP, +0xB8 AP that comes back by resting, +0xD4 and +0xD8 the most */
constexpr uint32_t kEnemies = 0x801C6EC0, kEnemy = 0x1C8;        /* six in a battle, the same places */
constexpr uint32_t kHp = 0xB0, kAp = 0xB4, kResting = 0xB8, kMostHp = 0xD4, kMostAp = 0xD8;
constexpr uint32_t kTakeOff = 0x801D8ECC, kHit = 0x8011E130;     /* takes damage off somebody: +0xC whom, +0x10 the blow, whose +0xC is how much */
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
Choice s_health{"cheats.health"}, s_ap{"cheats.ap"}, s_enemies{"cheats.enemies"};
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
    if (health != NOBODY_FALLS && !enemies) return 0;
    const uint32_t who = psx_mod_read_word(kHit + 0xC), blow = psx_mod_read_word(kHit + 0x10), was = psx_mod_read_word(who + kHp);
    const int32_t much = (int32_t)psx_mod_read_word(blow + 0xC);
    func_override_call_original(cpu);
    if (much <= 0 || !was || psx_mod_read_word(who + kHp) == was) return 1;        /* healed, already down, or spared by the game */
    if (who >= kParty && who < kParty + 6 * kMember) {
        if (health == NOBODY_FALLS && !story_decides()) psx_mod_write_word(who + kHp, psx_mod_read_word(who + kMostHp));
    } else if (enemies) {
        psx_mod_write_word(who + kHp, 0);
    }
    return 1;
}

void fill(uint32_t now, uint32_t most, uint32_t top) {
    const uint32_t full = psx_mod_read_word(most);
    if (full && full <= top && psx_mod_read_word(now) < full) psx_mod_write_word(now, full);
}

constexpr uint32_t kTakeOffIs[] = {0x3C058012, 0x24A4E130, 0x8C82000C, 0x3C03000F};

struct Register {
    Register() {
        func_override_add_guarded("bof4.cheats.blow", kTakeOff, take_off, kTakeOffIs, 4, FO_CREDIT_SELF);
    }
} s_register;

}  // namespace

void bof4_cheats_step(void) {
    static bool fought = false;
    const bool ap = s_ap.now(), standing = s_health.now() == NOBODY_FALLS, fighting = in_battle();
    const bool rest = fought && !fighting && s_health.now();     /* the battle has just been left, won or not */
    fought = fighting;
    if (!ap && !standing && !rest) return;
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
        if (!ap) continue;
        fill(who + kAp, who + kMostAp, 9999);
        psx_mod_write_half(who + kResting, 0);
    }
}
