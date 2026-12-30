/* What the English version left out, put back. Each part is a switch, and off is the game as it was sold.
 *
 * Identify: Scias's cut skill. The skill, its spell and the window it opens are all still on the disc; only nobody learns it.
 * The window was made for single Japanese characters, so the English words in it run into each other. The game's own small
 * signs stand there now. Where the window is drawn, and that the skill is number 239, is from the documentation of bof4-recomp;
 * navarchos restored the skill first, in a patch for the disc.
 *
 * Scenes: the people, their movements and the sounds of a cut scene are still on the disc, too. In the English version only the
 * script of one of them ends early. While the map's people are put in place, that script is copied to free memory up to the cut,
 * and the rest is added there; nothing on the disc or in a save changes. The commands are in docs/FUNCTIONS.md. */
#include "bof4_where.h"
#include "bof4_options.h"
#include "bof4_voice.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

#ifndef BOF4_JAPAN
namespace {

constexpr uint32_t kText = us(0x80140B2C);                 /* draw a line of text: x, y, colour, letters at most; [sp+0x10] the text */
constexpr uint32_t kDrawMode = us(0x8016EA14), kAdd = us(0x8013AE34), kFree = us(0x80116CC0);   /* the next free packet, and adding it */
constexpr uint32_t kWindow = us(0x801E9868), kWindowCode = code(0x801E9868, 0, 0x27BDFFC0);      /* the window's code, while its spell is loaded */
constexpr uint32_t kSkill = 239, kScias = 3, kRecords = us(0x8011A94C), kRecord = 0x98, kSpells = 30, kSlots = 16;
constexpr uint32_t kWeak = 2, kStrong = 3;             /* the colours the window uses: red and blue */

bool s_identify, s_scenes;

/* The signs, on the sheet in video memory: the same ones that stand before the spells and the weapons in every list. */
struct Sign { uint8_t u, v; uint16_t palette; };
const Sign kElements[8] = {{216, 0xE8, 0x3C0D}, {204, 0xE8, 0x3C0D}, {192, 0xE8, 0x3C0D}, {180, 0xE8, 0x3C0D},    /* fire, wind, water, earth */
                           {168, 0xE8, 0x3C0E}, {120, 0xE8, 0x3C09}, {84, 0xE8, 0x3C0D}, {144, 0xE8, 0x3C0D}};    /* holy, weakening, sleep and the like, death */
const Sign kKinds[3] = {{36, 0xF4, 0x3C0E}, {60, 0xF4, 0x3C0E}, {72, 0xF4, 0x3C0E}};                              /* sword, gun, wand */

void add(CPUState *cpu, uint32_t size) { psx_mod_call_guest(cpu, kAdd, cpu->gpr[31], 1, size, 0, 0); }

void sign(CPUState *cpu, const Sign &s, int x, int y, uint32_t level) {
    const uint32_t at = (uint32_t)(x & 0xFFFF) | (uint32_t)y << 16;
    if (level == kWeak || level == kStrong) {          /* a plate behind it: red for weak, blue for strong */
        const uint32_t p = psx_mod_read_word(kFree);
        psx_mod_write_word(p, 0x03000000);
        psx_mod_write_word(p + 4, level == kWeak ? 0x601818A0 : 0x60903018);
        psx_mod_write_word(p + 8, at);
        psx_mod_write_word(p + 12, 12 | 12 << 16);
        add(cpu, 16);
    }
    psx_mod_write_word(cpu->gpr[29] + 0x10, 0);
    psx_mod_call_guest(cpu, kDrawMode, cpu->gpr[31], psx_mod_read_word(kFree), 0, 0, 15);
    add(cpu, 12);
    const uint32_t p = psx_mod_read_word(kFree);
    psx_mod_write_word(p, 0x04000000);
    psx_mod_write_word(p + 4, 0x64808080);
    psx_mod_write_word(p + 8, at);
    psx_mod_write_word(p + 12, s.u | s.v << 8 | (uint32_t)s.palette << 16);
    psx_mod_write_word(p + 16, 12 | 12 << 16);
    add(cpu, 20);
}

int text(CPUState *cpu) {
    bof4_voice_line(cpu);
    const uint32_t from = cpu->gpr[31];
    if (from < kWindow || from > kWindow + 0x800 || psx_mod_read_word(kWindow) != kWindowCode) return 0;
    const int x = (int16_t)cpu->gpr[4], y = (int16_t)cpu->gpr[5], n = (int)(cpu->gpr[18] & 0xFF);
    const auto element = [&](int e) { sign(cpu, kElements[e], x + e, y, cpu->gpr[6]); return 1; };     /* one dot more between them */
    const auto letter = [&](char c) { psx_mod_write_byte(psx_mod_read_word(cpu->gpr[29] + 0x10), (uint8_t)c); };
    switch (from) {
    case us(0x801E9A50): letter('/'); return 0;            /* HP now / HP at most: it was a "?" */
    case us(0x801E9AFC): return n < 4 ? element(n) : 0;
    case us(0x801E9B64): return element(4);
    case us(0x801E9BEC): return n < 3 ? element(5 + n) : 0;
    case us(0x801E9C90):
        if (n < 3) { sign(cpu, kKinds[n], x + n, y, cpu->gpr[6]); return 1; }
        cpu->gpr[4] = (uint32_t)(x + 6);               /* "Dragon" has room and no sign of its own */
        return 0;
    case us(0x801E9E48): case us(0x801E9F94):                  /* "?????": as wide as letters here. The game keeps one "?" for both */
        letter('?');
        cpu->gpr[4] = (uint32_t)(x - 4 * n);
        return 0;
    }
    return 0;
}

/* ---- the scenes */

constexpr uint32_t kPlacePeople = us(0x801DFDBC), kMap = us(0x8011C944);       /* it runs once for each arrival, before any script does */
constexpr uint32_t kTexts = us(0x80010000), kFreeText = us(0x80016000), kFreeScript = us(0x801F8000);     /* behind the biggest map's own */

struct Scene {
    uint32_t map, pointer, script, cut;                /* who points at the script, where it begins and where it was cut */
    uint8_t was[4];                                    /* what stands there on the disc */
    const uint8_t *rest;
    uint32_t size;
    uint32_t text;                                     /* the number of a line that was cut with it, or 0 */
    const char *line;
};

/* The guarded gate: Ryu is told to hold Ursula back and puts his hand in the wrong place. She looks at it, then at him. */
const uint8_t kGate[] = {0x18, 0x0C,                   /* wait for step 12 */
                         0x08, 0x05, 0x01, 0xC1,       /* the first movement */
                         0x0F, 0x10, 0x01, 0x42, 0x07, 0x44, 0xC2, 0x61, 0x02, 0xC1,
                         0x0F, 0x10, 0x03, 0x08, 0x06, 0x01, 0x1B, 0x07,           /* the second one, to its end */
                         0x18, 0x12, 0x02};            /* wait for step 18, then leave */

/* The castle, near the end of Fou-Lu's part: what he does after "Foolish mortal!", and what Yuna has to say about it. */
const uint8_t kThrone[] = {0x17, 0x18, 0x10,           /* next step; wait for step 16 */
                           0x42, 0x05, 0x44, 0x18, 0x11,
                           0x0F, 0x09, 0x00, 0x18, 0x12, 0xC0, 0x0C,
                           0xD0, 0x04, 0x02, 0x17,     /* turns round */
                           0x08, 0x0E, 0x01, 0x18, 0x14, 0x37, 0x0F, 0x08,
                           0x10, 0x00, 0x1E, 0x00, 0x0B, 0x0F, 0x09, 0x01,
                           0x08, 0x10, 0x01, 0x18, 0x16, 0x14, 0xC4};               /* the last movement, and the end */

const Scene kScenes[] = {
    {0x101F, us(0x801F2034), us(0x801F1FCC), us(0x801F1FF9), {0x18, 0x12, 0x02, 0x0B}, kGate, sizeof kGate, 0, nullptr},
    {0x049D, us(0x801F4D6C), us(0x801F4A88), us(0x801F4B03), {0xC0, 0x20, 0x48, 0x02}, kThrone, sizeof kThrone, 29,
     "\x17\x02\x02\"Well! So that is\x01\x09V\x01...\x02" "Even in the hands\x01of a fool, it has\x01wounded a god.\""},
};

int place_people(CPUState *cpu) {
    bof4_store_arrive(cpu);
    if (!s_scenes) return 0;
    for (const Scene &s : kScenes) {
        if (psx_mod_read_half(kMap) != s.map || psx_mod_read_word(s.pointer) != s.script) continue;
        bool same = true;
        for (uint32_t i = 0; i < 4; i++) same = same && psx_mod_read_byte(s.cut + i) == s.was[i];
        if (!same) continue;                           /* a patched disc: it has its own idea of the scene */
        uint32_t to = kFreeScript;
        for (uint32_t at = s.script; at < s.cut; at++) psx_mod_write_byte(to++, psx_mod_read_byte(at));
        for (uint32_t i = 0; i < s.size; i++) psx_mod_write_byte(to++, s.rest[i]);
        psx_mod_write_word(s.pointer, kFreeScript);
        if (s.line) {
            uint32_t i = 0;
            do psx_mod_write_byte(kFreeText + i, (uint8_t)s.line[i]); while (s.line[i++]);
            psx_mod_write_half(kTexts + 2 * s.text, (uint16_t)(kFreeText - kTexts));
        }
    }
    return 0;
}

struct Register {
    Register() {
        func_override_add("bof4.identify", kText, text, FO_CREDIT_SELF);
        func_override_add("bof4.scenes", kPlacePeople, place_people, FO_CREDIT_SELF);
    }
} s_register;

}  // namespace

/* Scias has the skill exactly while the switch is on, also in a game saved before. */
void bof4_uncut_step(void) {
    static unsigned seen = ~0u;
    if (seen != bof4_options_generation) {
        seen = bof4_options_generation;
        s_identify = bof4_option_index("uncut.identify") > 0;
        s_scenes = bof4_option_index("uncut.scenes") > 0;
    }
    const uint32_t who = kRecords + kScias * kRecord, spells = who + kSpells, level = psx_mod_read_half(who + 10);
    if (psx_mod_read_byte(who + 8) != kScias || level < 1 || level > 99) return;       /* no game is running yet */
    uint32_t at = 0, end = 0;
    while (at < kSlots && psx_mod_read_byte(spells + at) != kSkill) at++;
    while (end < kSlots && psx_mod_read_byte(spells + end)) end++;
    if (s_identify && at == kSlots && end < kSlots) psx_mod_write_byte(spells + end, kSkill);
    if (!s_identify && at < kSlots)
        for (; at < kSlots; at++) psx_mod_write_byte(spells + at, at + 1 < kSlots ? psx_mod_read_byte(spells + at + 1) : 0);
}
#else                                                  /* the Japanese game never lost any of this */
void bof4_uncut_step(void) {}
#endif
