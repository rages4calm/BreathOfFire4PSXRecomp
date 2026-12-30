/* Clear descriptions. Most of the game's own lines already say what a thing does, in numbers; these are the ones that keep
 * something to themselves. Our words, from what the game's code does (damage: 801D3C80 on; equipment: 80193950, 80193C80).
 * That there is something to tell about these was found by bof4-recomp. */
#include "bof4_where.h"
#include <cstdint>
#include <cstring>

#include "bof4_options.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

#ifndef BOF4_JAPAN
namespace {

constexpr uint32_t kGetText = us(0x8014C0DC);              /* (id): where the text is */
constexpr uint32_t kLines = us(0x80017000), kSize = 576 * 2;               /* the descriptions, ids from 0x4000, begin with a list of where each is */
constexpr uint32_t kOwn = us(0x8001E000), kRoom = 80;      /* ours go here; the game never keeps anything there */

/* Codes of the game's text: a number (1 power or defence, 2 weight), the element, the name of a skill, the end of a line. */
#define PWR "Pwr\7\1 Wgt\7\2 "
#define DEF "Def\7\1 Wgt\7\2 "
#define ELEMENT "\7\6"
#define NEXT "\1"
#define SKILL(n) "\5\2\11" n "\4\6"

const struct { uint16_t id; const char *text; } kClear[] = {
    {0x40D4, PWR " 1.5x vs. dragons." NEXT "Has same effect as " SKILL("\46") "."},               /* Dragon Blade */
    {0x40D7, PWR " 2x damage at full HP," NEXT "1x at half. Costs 1/16 HP a turn."},                   /* Cursed Sword */
    {0x40DD, PWR NEXT "1.5x damage to dragons."},                                                       /* Cleaver */
    {0x40FA, PWR " Damage +25% to" NEXT "higher levels, -25% to the rest."},                          /* Linked Pole */
    {0x410E, PWR " Ranged attack" NEXT "1.5x damage to demons."},                                       /* Ghostbuster */
    {0x4203, PWR NEXT "3x damage to the Endless."},                                                     /* Dragonslayer */
    {0x406F, DEF " Strong vs. Mind," NEXT "Status and Death attacks."},                                 /* Mist Armor */
    {0x4087, DEF " Resists Mind," NEXT "Status and Death attacks."},                                    /* Holy Robe */
    {0x4088, DEF " Stops Mind, Status" NEXT "and Death attacks. Weak vs. Holy."},                       /* Phantom Dress */
    {0x4089, DEF " Strong vs. Mind," NEXT "Status and Death attacks."},                                 /* Diana's Dress */
    {0x408A, DEF NEXT "Resists Holy attacks."},                                                         /* Angel's Vest */
    {0x4228, DEF " Strong vs. Fire," NEXT "weak vs. Water."},                                           /* the four Rigs */
    {0x4229, DEF " Strong vs. Wind," NEXT "weak vs. Earth."},
    {0x422A, DEF " Strong vs. Water," NEXT "weak vs. Fire."},
    {0x422B, DEF " Strong vs. Earth," NEXT "weak vs. Wind."},
    {0x4092, DEF NEXT "Stops Death attacks."},                                                          /* Divine Helm */
    {0x4096, DEF " Resists Mind," NEXT "Status and Death attacks."},                                    /* Dragon Helm */
    {0x40AF, "Holy attacks heal the wearer." NEXT "Healing magic is at maximum level."},               /* Topaz Tear */
};

bool on(void) {
    static unsigned seen = ~0u;
    static bool clear;
    if (seen != bof4_options_generation) {
        seen = bof4_options_generation;
        clear = bof4_option_index("comfort.descriptions") == 1;
    }
    return clear;
}

int get_text(CPUState *cpu) {
    const uint32_t id = cpu->gpr[4] & 0xFFFF;
    if (id >> 12 != 4 || !on() || psx_mod_read_half(kLines) != kSize) return 0;        /* another file can lie there */
    uint32_t at = kOwn;
    for (const auto &[which, text] : kClear) {
        if (which == id) {
            uint32_t i = 0;
            do psx_mod_write_byte(at + i, (uint8_t)text[i]); while (text[i++]);
            cpu->gpr[2] = at;
            return 1;
        }
        at += kRoom;
    }
    return 0;
}

struct Register {
    Register() { func_override_add("bof4.descriptions", kGetText, get_text, FO_CREDIT_SELF); }
} s_register;

}  // namespace
#endif
