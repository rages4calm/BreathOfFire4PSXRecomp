/* The game made easier or quicker, one switch for each part: random battles, experience, money, the pace of battles and of
 * people's talk, what it tells about an enemy, where the menu saves, the order in the bag, and Shift, the game's own magic for travelling.
 *
 * Which bytes hold these numbers is from the documentation of bof4-recomp. */
#include "bof4_where.h"
#include <algorithm>
#include <bitset>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <utility>

#include "bof4_options.h"
#include "bof4_voice.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kCountStep = us(0x801D728C), kLeader = us(0x801172AF);    /* somebody took a step; 1 when that means a battle. Who leads */
constexpr uint32_t kDash = us(0x801D930C), kDashButton = us(0x80116D8C), kHolds = 0xE6, kHow = 0xD4, kLeads = us(0x801172AF);    /* (who): does this step go fast; which button that is; what this one holds; how they go; who leads */
constexpr uint32_t kWon = us(0x801CCA50), kFade = us(0x8011C99E);        /* a won battle: waits until the fade is over (4), then counts once */
constexpr uint32_t kExp = us(0x8011DF48), kZenny = us(0x8011DF4C);       /* what the battle gives */
constexpr uint32_t kShare = us(0x801CDDB0), kShares = us(0x801C8390);    /* shares the experience out; one word for each of six places */
constexpr uint32_t kRyu = us(0x8011A958), kFouLu = kRyu + 6 * 0x98;  /* their experience. The one who is away gets a share at once, never less than 1 */
constexpr uint32_t kParty = us(0x8011DFA4), kMembers = us(0x8011DEDC);   /* who is in the party, whether fighting or waiting; how many */
constexpr uint32_t kSaved = us(0x8011A94C), kRecord = 0x98;          /* the characters: +0xA the level, +0x12 their state, 0x8000 is down */
constexpr uint32_t kLess = us(0x801D0AA0);                 /* a lower level learns more: for 0 to 5 levels below the highest */
constexpr uint32_t kMost = 9999999;                    /* the most experience a member can have */

constexpr uint32_t kMode = us(0x80114850), kPhase = us(0x8011DED4);      /* 5 is a battle; what the battle is doing */
constexpr uint32_t kFrameWait = behind(0x801396D8, 0x801617B4);            /* where the game's main loop goes on after waiting for the next picture */
constexpr uint32_t kBegins = us(0x8013A15C);               /* what it does first then */
constexpr uint32_t kClock = us(0x8018F150);                /* one step of the play time, and of the time left where there is a limit */
constexpr uint32_t kLetters = us(0x8014C884), kBox = us(0x8011DECC);     /* prints the next letters; the message box that is open */
constexpr uint32_t kPace = us(0x8011AD74), kPaces = us(0x801745FC);      /* the text speed chosen in the game's menu; for each: steps between letters, and at +3 whether the next follows at once */
constexpr uint32_t kScript = us(0x801DC798), kNextWord = 0xB0;       /* (who): goes on with somebody's script; where in it they are */
constexpr uint32_t kStepNumber = us(0x8011B7A4), kMap = us(0x8011C944);  /* what the scripts of a scene keep step by; which map this is */
constexpr uint32_t kCameraLeft = us(0x8011A92A), kFieldState = us(0x80114870);       /* how many steps the camera's way still takes; 2: a message is open */
constexpr uint32_t kEnemyBar = us(0x801C2924), kWindow = us(0x8011DE24); /* the bar beside an enemy that is chosen; its window: +8 and +10 where, +12 whose */
constexpr uint32_t kEnemies = us(0x801C6EC0), kEnemy = 0x1C8;        /* six of them: +0xB0 the HP left, +0x11D whether the bar is shown and not a ? */
constexpr uint32_t kPrint = us(0x80140A78), kNumber = us(0x80141104), kFormat = us(0x801AA660), kText = us(0x8011A64C), kPacket = us(0x80116CC0);
constexpr uint32_t kPlace = us(0x801D91F0);                /* (map): 1 = the world map; 2 = a place that has its own way to rest */
constexpr uint32_t kSaveLine = us(0x801EB292), kSaveChosen = behind(0x801AA40C, 0x801D91F0), kSaveDrawn = behind(0x801AB668, 0x801D91F0);        /* the main menu asks that twice: may Save be chosen, is it grey */

constexpr uint32_t kKnowsShift = us(0x801F0D1C), kShiftList = us(0x801F0D64), kDots = us(0x800F96D0), kDotsWide = us(0x800F9998);     /* on the world map: is Shift known; the list of places to go to; draws the places, those where the party has been in red */
constexpr uint32_t kShiftTo = us(0x801F16A0), kBeen = us(0x8011B750);    /* (the cursor): the place under it where the party has been, or 0xFF; a bit for each */
constexpr uint32_t kNowhere = us(0x801172AE), kShift = us(0x8011B893);   /* bit 1: no Shift here; bit 0: Shyde has taught it */
constexpr uint32_t kSpots = us(0x800FAE9C), kSpot = 20, kRoads = us(0x800FA8A8), kRoad = 12, kLists = us(0x800FB788), kHere = us(0x8011B728), kStory = us(0x8011B7D0);    /* the world map: its places, its roads, what shows them; the place the party is at */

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
    s_enemy{"comfort.enemy_hp"}, s_save{"comfort.save"}, s_fallen{"comfort.share"}, s_bag{"comfort.bag"}, s_run{"comfort.run"}, s_shift{"comfort.shift"};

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

/* Always running: the button means the opposite. Where nobody can run, that stays so. Only for the one who leads: the others run when
 * the game finds that they fell behind, and it presses the button for them. Twice as fast: the game has such a step, two ticks to a
 * square, for somebody who is very far behind; +0xD4, bit 3 asks for it. */
int dash(CPUState *cpu) {
    if (!s_run.now()) return 0;
    const uint32_t at = cpu->gpr[4] + kHolds;
    const uint8_t holds = psx_mod_read_byte(at);
    if (psx_mod_read_byte(cpu->gpr[4] + 1) == psx_mod_read_byte(kLeads)) psx_mod_write_byte(at, holds ^ psx_mod_read_byte(kDashButton));
    func_override_call_original(cpu);
    psx_mod_write_byte(at, holds);
    if (const uint32_t how = at - kHolds + kHow; s_run.now() == 2 && cpu->gpr[2] & 0xFF) psx_mod_write_half(how, psx_mod_read_half(how) | 8);
    return 1;
}

constexpr uint32_t kTimes[] = {0, 1, 2, 4, 8, 16};

int won(CPUState *) {
    if (psx_mod_read_byte(kFade) != 4) return 0;
    for (const auto &[at, choice] : {std::pair<uint32_t, Choice *>{kExp, &s_exp}, {kZenny, &s_zenny}})
        if (choice->now() != 1) psx_mod_write_word(at, (uint32_t)std::min<uint64_t>((uint64_t)psx_mod_read_word(at) * kTimes[choice->now()], kMost));
    return 0;
}

/* Whoever is down gets what they would have as one of those standing, or half of it. Not when one alone takes it all, which a piece of
 * equipment can do. */
void teach_the_fallen() {
    const int members = std::min<int>(psx_mod_read_byte(kMembers), 6);
    struct { uint32_t level; bool down; } who[6];
    uint32_t top = 0, share = 0, weight = 0;
    const auto less = [&](uint32_t level) { return psx_mod_read_byte(kLess + (level > top ? 0 : std::min(top - level, 5u))); };
    for (int i = 0; i < members; i++) {
        const uint8_t id = psx_mod_read_byte(kParty + i);
        if (id > 6) return;
        const uint32_t record = kSaved + id * kRecord;
        who[i] = {psx_mod_read_byte(record + 0xA), (psx_mod_read_half(record + 0x12) & 0x8000) != 0};
        if (!who[i].down) top = std::max(top, who[i].level);
    }
    for (int i = 0; i < members; i++) {
        if (who[i].down) continue;
        const uint32_t got = psx_mod_read_word(kShares + 4 * i);
        if (!got) return;
        share = got, weight = less(who[i].level);
    }
    if (!weight) return;
    for (int i = 0; i < members; i++)
        if (who[i].down) psx_mod_write_word(kShares + 4 * i, share * less(who[i].level) / weight / (s_fallen.now() == 1 ? 2 : 1));
}

/* The shares are worked out from what the battle gives as shipped and multiplied afterwards: the game's own sum has no room
 * for more than about 200000. */
int share(CPUState *cpu) {
    const uint32_t times = kTimes[s_exp.now()], all = psx_mod_read_word(kExp);
    if (times == 1 && !s_fallen.now()) return 0;
    if (!times) return 1;                              /* the shares are 0 already */
    const uint32_t away[] = {kRyu, kFouLu}, had[] = {psx_mod_read_word(kRyu), psx_mod_read_word(kFouLu)};
    const auto more = [times](uint32_t n) { return (uint32_t)std::min<uint64_t>((uint64_t)n * times, kMost); };
    psx_mod_write_word(kExp, (all + times - 1) / times);
    func_override_call_original(cpu);
    psx_mod_write_word(kExp, all);
    if (s_fallen.now()) teach_the_fallen();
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
    bof4_voice_script();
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

/* A scene is several people, things and a camera, each with a script of its own (docs/FUNCTIONS.md). They keep step by one number:
 * command 17 adds one to it when somebody is done, 18 waits until it is exactly n, 19 sets it. With faster text the talking is
 * over sooner and adds one again while somebody else is still on the way. That one then waits for a number that has passed, and the
 * scene never goes on. So with faster text a script that was running before its number came, and finds that it has been and gone,
 * goes on. The number going back, another map or another script begin a new count. A number that is set far ahead has not passed those
 * between: the very first scene is set to 50 before it begins to count at 1.
 * Command 16 waits the same way until the camera has exactly n steps left. Whoever comes too late for that has to wait for the next way
 * of the camera, and some scripts mean just that. So only after five seconds in which nobody talks and the camera stands still. */
struct Count {
    uint8_t now = 0, first = 0;
    uint32_t round = 1, map = ~0u;
    std::bitset<256> been;
    void look(bool one_by_one) {
        const uint32_t here = psx_mod_read_half(kMap);
        const uint8_t is = psx_mod_read_byte(kStepNumber);
        if (here != map || is < now) { map = here; ++round; been.reset(); first = is; }
        else if (one_by_one && is - now <= 4) for (unsigned n = now; n < is; ++n) been.set(n);
        been.set(now = is);
    }
} s_count;
struct Follower { uint32_t who = 0, next = 0, round = 0; uint8_t at = 0, waits = 0; } s_followers[64];     /* where each script stopped last, and the last number it is known to have kept step with */
unsigned s_next_follower;

int script(CPUState *cpu) {
    if (!s_text.now()) return 0;
    constexpr uint8_t kWait = 0x18, kWaitCamera = 0x16;
    const uint32_t who = cpu->gpr[4], next = psx_mod_read_word(who + kNextWord);
    Follower *f = std::find_if(std::begin(s_followers), std::end(s_followers), [who](const Follower &one) { return one.who == who; });
    if (f == std::end(s_followers)) f = &s_followers[s_next_follower++ % std::size(s_followers)], *f = {who};
    s_count.look(false);
    if (f->next != next) f->at = s_count.now;              /* somebody gave it another script */
    else if (f->round != s_count.round) f->at = s_count.first;
    f->round = s_count.round;
    if (psx_mod_read_byte(next) == kWait) {
        const uint8_t wanted = psx_mod_read_byte(next + 1);
        const bool late = s_count.now > wanted && s_count.been[wanted] && f->at < wanted;
        if (late || s_count.now == wanted) f->at = wanted;
        if (late) {
            std::fprintf(stderr, "[bof4] scene: a script came late for step %u, it is %u by now\n", wanted, s_count.now);
            psx_mod_write_word(who + kNextWord, next + 2);
        }
    }
    const bool stuck = f->next == next && psx_mod_read_byte(next) == kWaitCamera && (psx_mod_read_byte(next + 1) | psx_mod_read_byte(next + 2)) && !psx_mod_read_half(kCameraLeft) && psx_mod_read_byte(kFieldState) != 2;
    f->waits = stuck ? f->waits + 1 : 0;
    if (f->waits >= 150) {
        std::fprintf(stderr, "[bof4] scene: a script came late for the camera\n");
        psx_mod_write_word(who + kNextWord, next + 3);
        f->waits = 0;
    }
    const uint8_t before = s_count.now;
    func_override_call_original(cpu);
    s_count.look(true);
    const uint32_t end = psx_mod_read_word(who + kNextWord);
    if (s_count.now != before || end < next || end > next + 0x100) f->at = s_count.now;      /* it counted itself, or went back in its script or on to another */
    f->round = s_count.round;
    f->next = end;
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

#ifdef BOF4_JAPAN
/* The menu's line for it begins with "On the world map," in blue. */
void save_line(bool anywhere) {
    static const uint8_t line[] = {5, 4, 0xD9, 0x5D, 0xD6, 0xF3, 0xCC, 0xE1, 0xFB, 6, 0xA2, 0x20, 0xBB, 0x5D, 0xF6, 0x8A, 0x62, 0x67, 0x72, 0x61, 0x7C, 0x6A, 0};
    constexpr uint32_t whole = sizeof line, rest = 12;
    const bool now = psx_mod_read_byte(kSaveLine) == line[rest];
    if (now == anywhere) return;
    const uint8_t *const is = line + (now ? rest : 0);
    for (uint32_t i = 0; i < whole - (now ? rest : 0); i++) if (psx_mod_read_byte(kSaveLine + i) != is[i]) return;
    for (uint32_t i = 0; i < whole; i++) psx_mod_write_byte(kSaveLine + i, line[std::min(i + (anywhere ? rest : 0), whole - 1)]);
}
#else
/* The menu's line for it is "Save game (World Map only)". */
void save_line(bool anywhere) {
    static const char line[] = "Save game";
    for (uint32_t i = 0; line[i]; i++) if (psx_mod_read_byte(kSaveLine + i) != (uint8_t)line[i]) return;
    psx_mod_write_byte(kSaveLine + 9, anywhere ? 0 : ' ');
}
#endif

/* A save holds the map and the place on it, whichever map it is: some have a statue that saves. */
int place(CPUState *cpu) {
    const uint32_t asks = cpu->gpr[31];
    save_line(s_save.now());
    if (!s_save.now() || asks != kSaveChosen && asks != kSaveDrawn) return 0;
    cpu->gpr[2] = 1;
    return 1;
}

/* The bag in order, done as the menu, a shop or a battle opens, before anything points at a place in it. A weapon's kind says
 * whose it is, an armor's whether it is a robe. Accessories and plain things stand in the game's own order. */
void sort_bag() {
    struct Table { uint32_t bag, rows, size, power; };
    static const Table kTables[] = {{us(0x8011AD98), 0, 0, 0}, {us(0x8011AF98), us(0x8019A154), 14, 8}, {us(0x8011B198), us(0x8019A624), 12, 6}, {us(0x8011B398), 0, 0, 0}};
    for (const Table &table : kTables) {
        struct Thing { uint8_t id, count; int kind, power; } things[128];
        int n = 0;
        for (uint32_t i = 0; i < 128; i++) {
            const uint8_t id = psx_mod_read_byte(table.bag + 2 * i);
            if (!id) continue;
            const uint32_t row = table.rows + id * table.size;
            things[n++] = {id, psx_mod_read_byte(table.bag + 2 * i + 1), table.rows ? psx_mod_read_byte(row + 2) : 0, table.rows ? psx_mod_read_half(row + table.power) : 0};
        }
        std::stable_sort(things, things + n, [](const Thing &a, const Thing &b) {
            return a.kind != b.kind ? a.kind < b.kind : a.power != b.power ? a.power > b.power : a.id < b.id;
        });
        for (int i = 0; i < 128; i++) {
            const uint8_t id = i < n ? things[i].id : 0, count = i < n ? things[i].count : 0;
            if (psx_mod_read_byte(table.bag + 2 * i) != id) psx_mod_write_byte(table.bag + 2 * i, id);
            if (psx_mod_read_byte(table.bag + 2 * i + 1) != count) psx_mod_write_byte(table.bag + 2 * i + 1, count);
        }
    }
}

/* Shift from the start. The game teaches it late, in Shyde, and keeps note of the places from then on; with this it keeps note
 * from the first day. Until Shyde one gets only where the open roads lead, so nobody is where the story does not expect them. */
int knows_shift(CPUState *cpu) {
    if (!s_shift.now()) return 0;
    cpu->gpr[2] = !(psx_mod_read_byte(kNowhere) & 2);
    return 1;
}
bool shown(uint32_t code, uint32_t bit) {              /* is this place or road open: a bit of the story, or a list of (area, bit, what it should be) */
    const auto told = [](uint32_t area, uint32_t n) { return psx_mod_read_byte(kStory + 4 * area + n / 8) >> n % 8 & 1; };
    if (code == 0xFF) return true;
    if (!(code & 0x80)) return told(code, bit);
    for (uint32_t at = psx_mod_read_word(kLists + 4 * bit); psx_mod_read_byte(at); at += 3)
        if (told(psx_mod_read_byte(at), psx_mod_read_byte(at + 1)) != (psx_mod_read_byte(at + 2) & 1)) return false;
    return true;
}
int near_only(CPUState *cpu) {        /* for whatever looks at where the party has been: only what the open roads lead to */
    if (!s_shift.now() || psx_mod_read_byte(kShift) & 1) return 0;
    constexpr uint32_t kMany = 108, kBytes = (kMany + 7) / 8;
    bool seen[kMany] = {};
    uint32_t line[kMany], n = 0;
    if (const uint32_t from = (psx_mod_read_word(kHere) - kSpots) / kSpot; from < kMany) seen[line[n++] = from] = true;
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t spot = kSpots + kSpot * line[i];
        for (uint32_t way = 0; way < 4; ++way) {
            const uint32_t road = psx_mod_read_byte(spot + 4 + way), next = psx_mod_read_byte(spot + 8 + way);
            if (road == 0xFF || next >= kMany || seen[next]) continue;
            const uint32_t is = kRoads + kRoad * road, there = kSpots + kSpot * next;
            if (shown(psx_mod_read_byte(is + 8), psx_mod_read_byte(is + 9)) && shown(psx_mod_read_byte(there + 2), psx_mod_read_byte(there + 3))) seen[line[n++] = next] = true;
        }
    }
    uint8_t been[kBytes];
    for (uint32_t i = 0; i < kBytes; ++i) {
        uint8_t reach = 0;
        for (uint32_t k = 8 * i; k < 8 * i + 8 && k < kMany; ++k) reach |= seen[k] << k % 8;
        psx_mod_write_byte(kBeen + i, (been[i] = psx_mod_read_byte(kBeen + i)) & reach);
    }
    func_override_call_original(cpu);
    for (uint32_t i = 0; i < kBytes; ++i) psx_mod_write_byte(kBeen + i, been[i]);
    return 1;
}

/* The first words of each: this code is loaded from the disc when it is needed, and other code can stand in its place. */
constexpr uint32_t kDashIs[] = {code(0x801D930C, 0, 0x3C028011), code(0x801D930C, 1, 0x944372AA), code(0x801D930C, 2, 0x27BDFFE8), code(0x801D930C, 3, 0xAFB00010)}, kCountStepIs[] = {code(0x801D728C, 0, 0x3C028011), code(0x801D728C, 1, 0x944272AA), code(0x801D728C, 2, 0x27BDFFE8), code(0x801D728C, 3, 0xAFB00010)}, kShareIs[] = {code(0x801CDDB0, 0, 0x00003021), code(0x801CDDB0, 1, 0x3C028012), code(0x801CDDB0, 2, 0x2444DED4), code(0x801CDDB0, 3, 0x90830008)},
                   kWonIs[] = {code(0x801CCA50, 0, 0x27BDFFE0), code(0x801CCA50, 1, 0xAFBF001C), code(0x801CCA50, 2, 0xAFB20018), code(0x801CCA50, 3, 0xAFB10014)}, kClockIs[] = {code(0x8018F150, 0, 0x3C028012), code(0x8018F150, 1, 0x2445A94C), code(0x8018F150, 2, 0x8CA70444), code(0x8018F150, 3, 0x240203E7)},
                   kScriptIs[] = {code(0x801DC798, 0, 0x27BDFFB0), code(0x801DC798, 1, 0xAFB20030), code(0x801DC798, 2, 0x00809021), code(0x801DC798, 3, 0xAFBF004C)}, kEnemyBarIs[] = {code(0x801C2924, 0, 0x27BDFFD8), code(0x801C2924, 1, 0xAFB20020), code(0x801C2924, 2, 0x3C128012), code(0x801C2924, 3, 0x8E47DE24)},
                   kKnowsShiftIs[] = {code(0x801F0D1C, 0, 0x3C028011), code(0x801F0D1C, 1, 0x904272AE), code(0x801F0D1C, 2, 0x27BDFFE8), code(0x801F0D1C, 3, 0x30420002)}, kShiftToIs[] = {code(0x801F16A0, 0, 0x27BDFFE8), code(0x801F16A0, 1, 0x34038000), code(0x801F16A0, 2, 0xAFBF0014), code(0x801F16A0, 3, 0xAFB00010)},
                   kShiftListIs[] = {code(0x801F0D64, 0, 0x27BDFFD0), code(0x801F0D64, 1, 0xAFB3001C), code(0x801F0D64, 2, 0x00809821), code(0x801F0D64, 3, 0x3C028010)}, kDotsIs[] = {code(0x800F96D0, 0, 0x27BDFFD8), code(0x800F96D0, 1, 0xAFB40020), code(0x800F96D0, 2, 0x0080A021), code(0x800F96D0, 3, 0xAFBF0024)}, kDotsWideIs[] = {code(0x800F9998, 0, 0x27BDFFB0), code(0x800F9998, 1, 0xAFB60040), code(0x800F9998, 2, 0x0080B021), code(0x800F9998, 3, 0x26C4000C)},
                   kPlaceIs[] = {code(0x801D91F0, 0, 0x27BDFFD8), code(0x801D91F0, 1, 0x24020805), code(0x801D91F0, 2, 0xA7A20000), code(0x801D91F0, 3, 0x3402FFFF)};

int begins(CPUState *) {
    static uint32_t was = 0;
    const uint32_t mode = psx_mod_read_half(kMode);
    if (mode != was && s_bag.now() && (mode == 3 || mode == 5 || mode == 7)) sort_bag();        /* the menu, a battle, a shop */
    was = mode;
    /* A wider picture has more in it. The console needs longer for that than it has, and the game would run slower: Kyria at two thirds
     * of its speed at 16:9, at half of it at 48:9. Not in the opening, which is never wide: its movie counts how long the disc takes and
     * would give up too early, again and again. */
    if (mode && (pace() > 1 || psx_mod_widescreen_view_x_margin() > 0)) psx_mod_set_guest_cycle_scale_gate(1);
    return 0;
}

struct Register {
    Register() {
        func_override_add("bof4.comfort.begins", kBegins, begins, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.step", kCountStep, count_step, kCountStepIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.run", kDash, dash, kDashIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.won", kWon, won, kWonIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.clock", kClock, clock_step, kClockIs, 4, FO_CREDIT_SELF);
        func_override_add("bof4.comfort.letters", kLetters, letters, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.script", kScript, script, kScriptIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.enemy", kEnemyBar, enemy_bar, kEnemyBarIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.save", kPlace, place, kPlaceIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.shift", kKnowsShift, knows_shift, kKnowsShiftIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.shift_to", kShiftTo, near_only, kShiftToIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.shift_list", kShiftList, near_only, kShiftListIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.dots", kDots, near_only, kDotsIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.comfort.dots_wide", kDotsWide, near_only, kDotsWideIs, 4, FO_CREDIT_SELF);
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
