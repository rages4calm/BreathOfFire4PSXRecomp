/* The game made easier or quicker, one switch for each part: random battles, experience, money, the pace of battles and of
 * people's talk, what it tells about an enemy, where the menu saves.
 *
 * Which bytes hold these numbers is from the documentation of bof4-recomp. */
#include <algorithm>
#include <cstdint>
#include <utility>

#include "bof4_options.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kCountStep = 0x801D728C, kLeader = 0x801172AF;    /* somebody took a step; 1 when that means a battle. Who leads */
constexpr uint32_t kWon = 0x801CCA50, kFade = 0x8011C99E;        /* a won battle: waits until the fade is over (4), then counts once */
constexpr uint32_t kExp = 0x8011DF48, kZenny = 0x8011DF4C;       /* what the battle gives */
constexpr uint32_t kShare = 0x801CDDB0, kShares = 0x801C8390;    /* shares the experience out; one word for each of six places */
constexpr uint32_t kRyu = 0x8011A958, kFouLu = kRyu + 6 * 0x98;  /* their experience. The one who is away gets a share at once, never less than 1 */
constexpr uint32_t kMost = 9999999;                    /* the most experience a member can have */

constexpr uint32_t kMode = 0x80114850, kPhase = 0x8011DED4;      /* 5 is a battle; what the battle is doing */
constexpr uint32_t kFrameWait = 0x801396D8;            /* where the game's main loop goes on after waiting for the next picture */
constexpr uint32_t kBegins = 0x8013A15C;               /* what it does first then */
constexpr uint32_t kClock = 0x8018F150;                /* one step of the play time, and of the time left where there is a limit */
constexpr uint32_t kLetters = 0x8014C884, kBox = 0x8011DECC;     /* prints the next letters; the message box that is open */
constexpr uint32_t kPace = 0x8011AD74, kPaces = 0x801745FC;      /* the text speed chosen in the game's menu; for each: steps between letters, and at +3 whether the next follows at once */
constexpr uint32_t kEnemyBar = 0x801C2924, kWindow = 0x8011DE24; /* the bar beside an enemy that is chosen; its window: +8 and +10 where, +12 whose */
constexpr uint32_t kEnemies = 0x801C6EC0, kEnemy = 0x1C8;        /* six of them: +0xB0 the HP left, +0x11D whether the bar is shown and not a ? */
constexpr uint32_t kPrint = 0x80140A78, kNumber = 0x80141104, kFormat = 0x801AA660, kText = 0x8011A64C, kPacket = 0x80116CC0;
constexpr uint32_t kPlace = 0x801D91F0;                /* (map): 1 = the world map; 2 = a place that has its own way to rest */
constexpr uint32_t kSaveLine = 0x801EB292, kSaveChosen = 0x801AA40C, kSaveDrawn = 0x801AB668;        /* the main menu asks that twice: may Save be chosen, is it grey */

/* The place of an option's value in its list, asked again only when something changed. */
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
Choice s_battles{"comfort.encounters"}, s_exp{"comfort.exp"}, s_zenny{"comfort.zenny"}, s_pace{"comfort.battle_speed"}, s_text{"comfort.text_speed"},
    s_enemy{"comfort.enemy_hp"}, s_save{"comfort.save"};

/* Fewer battles: only every second or fourth step of the leader counts. More: a step counts two or four times. */
int count_step(CPUState *cpu) {
    static const struct { int every, times; } kHow[] = {{0, 0}, {4, 1}, {2, 1}, {1, 1}, {1, 2}, {1, 4}};
    static int steps = 0;
    const auto [every, times] = kHow[s_battles.now()];
    const uint32_t who = cpu->gpr[4];
    if (every == 1 && times == 1 || psx_mod_read_byte(who + 1) != psx_mod_read_byte(kLeader)) return 0;
    cpu->gpr[2] = 0;
    if (!every || ++steps % every) return 1;
    for (int i = 0; i < times && !cpu->gpr[2]; i++) {
        cpu->gpr[4] = who;
        func_override_call_original(cpu);
    }
    return 1;
}

constexpr uint32_t kTimes[] = {0, 1, 2, 4, 8, 16};

int won(CPUState *) {
    if (psx_mod_read_byte(kFade) != 4) return 0;
    for (const auto &[at, choice] : {std::pair<uint32_t, Choice *>{kExp, &s_exp}, {kZenny, &s_zenny}})
        if (choice->now() != 1) psx_mod_write_word(at, (uint32_t)std::min<uint64_t>((uint64_t)psx_mod_read_word(at) * kTimes[choice->now()], kMost));
    return 0;
}

/* The shares are worked out from what the battle gives as shipped and multiplied afterwards: the game's own sum has no room
 * for more than about 200000. */
int share(CPUState *cpu) {
    const uint32_t times = kTimes[s_exp.now()], all = psx_mod_read_word(kExp);
    if (times == 1) return 0;
    if (!times) return 1;                              /* the shares are 0 already */
    const uint32_t away[] = {kRyu, kFouLu}, had[] = {psx_mod_read_word(kRyu), psx_mod_read_word(kFouLu)};
    const auto more = [times](uint32_t n) { return (uint32_t)std::min<uint64_t>((uint64_t)n * times, kMost); };
    psx_mod_write_word(kExp, (all + times - 1) / times);
    func_override_call_original(cpu);
    psx_mod_write_word(kExp, all);
    for (uint32_t at = kShares; at < kShares + 24; at += 4) psx_mod_write_word(at, more(psx_mod_read_word(at)));
    for (int i = 0; i < 2; i++)
        if (const uint32_t has = psx_mod_read_word(away[i]); has > had[i]) psx_mod_write_word(away[i], std::min(had[i] + more(has - had[i]), kMost));
    return 1;
}

/* How many times faster than shipped the game runs now: only while a battle plays by itself. Choosing commands and the
 * screen after a battle keep their pace. */
unsigned pace() {
    const int faster = s_pace.now();
    if (!faster || psx_mod_read_half(kMode) != 5) return 1;
    const uint8_t phase = psx_mod_read_byte(kPhase);
    return phase == 1 || phase == 7 ? 1 : faster + 1;
}

/* The play time goes on as before. */
int clock_step(CPUState *) {
    static unsigned steps = 0;
    const unsigned times = pace();
    return times > 1 && ++steps % times;
}

/* Faster text: more letters in a step. Pauses, questions, the ends of pages and a pace the text itself asks for stay. */
int letters(CPUState *cpu) {
    const int fast = s_text.now();
    const uint32_t own = psx_mod_read_byte(kPace), wait = kPaces + own, more = wait + 3;
    if (!fast || own > 1) return 0;                    /* the third choice of the game's menu is a page at once already */
    const uint8_t waits = psx_mod_read_byte(wait), goes_on = psx_mod_read_byte(more);
    psx_mod_write_byte(wait, 0);
    if (fast == 2) psx_mod_write_byte(more, 1);
    const uint32_t box = psx_mod_read_word(kBox);
    for (int i = 0; i < 3; i++) {
        func_override_call_original(cpu);
        if (psx_mod_read_byte(box) != 0 || psx_mod_read_byte(box + 0x4E) != own) break;
    }
    psx_mod_write_byte(wait, waits);
    psx_mod_write_byte(more, goes_on);
    return 1;
}

/* A bar for every enemy, and what is left in numbers below it: where the game itself shows the damage of a combo. */
int enemy_bar(CPUState *cpu) {
    const int show = s_enemy.now();
    const uint32_t window = psx_mod_read_word(kWindow), who = (uint32_t)psx_mod_read_byte(window + 12) - 6;
    if (!show || who > 5) return 0;
    const uint32_t enemy = kEnemies + who * kEnemy, before = psx_mod_read_word(kPacket);
    const uint8_t known = psx_mod_read_byte(enemy + 0x11D);
    psx_mod_write_byte(enemy + 0x11D, 1);
    func_override_call_original(cpu);
    psx_mod_write_byte(enemy + 0x11D, known);
    if (show < 2 || psx_mod_read_word(kPacket) == before || psx_mod_read_byte(kPhase) == 3) return 1;
    psx_mod_call_guest(cpu, kPrint, cpu->gpr[31], kText, kFormat, psx_mod_read_word(enemy + 0xB0), 0);
    psx_mod_call_guest(cpu, kNumber, cpu->gpr[31], psx_mod_read_half(window + 8) + 6, psx_mod_read_half(window + 10) + 15, 0x10, kText);
    return 1;
}

/* The menu's line for it is "Save game (World Map only)". */
void save_line(bool anywhere) {
    static const char line[] = "Save game";
    for (uint32_t i = 0; line[i]; i++) if (psx_mod_read_byte(kSaveLine + i) != (uint8_t)line[i]) return;
    psx_mod_write_byte(kSaveLine + 9, anywhere ? 0 : ' ');
}

/* A save holds the map and the place on it, whichever map it is: some have a statue that saves. */
int place(CPUState *cpu) {
    const uint32_t asks = cpu->gpr[31];
    save_line(s_save.now());
    if (!s_save.now() || asks != kSaveChosen && asks != kSaveDrawn) return 0;
    cpu->gpr[2] = 1;
    return 1;
}

/* The first words of each: this code is loaded from the disc when it is needed, and other code can stand in its place. */
constexpr uint32_t kCountStepIs[] = {0x3C028011, 0x944272AA, 0x27BDFFE8, 0xAFB00010}, kShareIs[] = {0x00003021, 0x3C028012, 0x2444DED4, 0x90830008},
                   kWonIs[] = {0x27BDFFE0, 0xAFBF001C, 0xAFB20018, 0xAFB10014}, kClockIs[] = {0x3C028012, 0x2445A94C, 0x8CA70444, 0x240203E7},
                   kEnemyBarIs[] = {0x27BDFFD8, 0xAFB20020, 0x3C128012, 0x8E47DE24},
                   kPlaceIs[] = {0x27BDFFD8, 0x24020805, 0xA7A20000, 0x3402FFFF};

int begins(CPUState *) {
    if (pace() > 1) psx_mod_set_guest_cycle_scale_gate(1);
    return 0;
}

struct Register {
    Register() {
        func_override_add("bof4.comfort.begins", kBegins, begins, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.step", kCountStep, count_step, kCountStepIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.won", kWon, won, kWonIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.clock", kClock, clock_step, kClockIs, 4, FO_CREDIT_SELF);
        func_override_add("bof4.comfort.letters", kLetters, letters, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.enemy", kEnemyBar, enemy_bar, kEnemyBarIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.save", kPlace, place, kPlaceIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.share", kShare, share, kShareIs, 4, FO_CREDIT_SELF);
    }
} s_register;

}  // namespace

/* Faster battles: the game takes more steps in the same time. It waits for two blanks of the screen before each; so twice as
 * fast is one blank, 3 times is three steps in two blanks, 4 times is two steps in one. Music and sound keep their speed. The
 * console needs most of a blank for a step, so it also has to be faster then (see [timing] in game.toml), but not while it
 * waits: it counts how long that takes and would give up too early. */
int bof4_comfort_wait(CPUState *cpu) {
    static unsigned turn = 0;
    if ((int32_t)cpu->gpr[4] < 0 || cpu->gpr[4] == 1) return 0;        /* only asks how late it is */
    if (const int blanks = cpu->gpr[31] == kFrameWait ? bof4_loading_blanks() : -1; blanks >= 0) {
        cpu->gpr[2] = cpu->gpr[4] = 0;                 /* 0: only until the next blank */
        return !blanks;
    }
    const unsigned times = cpu->gpr[31] == kFrameWait ? pace() : 1;
    if (times == 1) {
        psx_mod_set_guest_cycle_scale_gate(0);
        return 0;
    }
    ++turn;
    if (times == 3 && turn % 3 == 0 || times == 4 && turn % 2 == 0) {
        cpu->gpr[2] = 0;
        return 1;
    }
    psx_mod_set_guest_cycle_scale_gate(0);
    cpu->gpr[4] = 0;                                   /* only until the next blank */
    return 0;
}
