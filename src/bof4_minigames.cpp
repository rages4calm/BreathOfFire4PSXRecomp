/* The small games: a word on how each one works when it begins, some that play themselves, and, for those who only want what
 * comes after them, the most points each time. The games themselves stay as they are: playing is pressing the buttons a
 * player would press.
 *
 * Every game but the contest on the mast adds its points through 80196034, so that is where the most is put in the place of what
 * was earned. What the most is comes from the code around each call. */
#include "bof4_where.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "bof4_options.h"
#include "bof4_voice.h"
#include "cpu_state.h"
#include "func_override.h"
#include "host_osd.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kAddPoints = us(0x80196034);            /* (how many, below zero takes away): never under 0 or over 99,999 */
constexpr uint32_t kMap = us(0x8011C944), kSection = us(0x8011C946), kMode = us(0x80114850), kStory = us(0x8011B7D0);
constexpr uint32_t kContestCall = us(0x801FA718), kContestRuns = us(0x801F8A28), kContest = us(0x801FA810);      /* drinking in Sarai */
constexpr uint32_t kBrokerCall = us(0x801F26B8), kBrokerRuns = us(0x801F1428), kBroker = us(0x801F26D4);         /* the one who sells what he knows */
constexpr uint32_t kWheel = us(0x8011B898);                /* the wheel at the Dam: +2 it wants a push, +4 strength left */
constexpr uint32_t kCraneScore = us(0x801F27D6), kRaceScore = us(0x801F7C0C), kRaceWay = us(0x801F7C1C), kRaceBest = us(0x8011B9AC);
constexpr uint32_t kPaid = us(0x801F26CE), kOffer = us(0x801F26D0), kDigit = us(0x801F26D6);     /* the broker: given so far, this offer, which digit */
constexpr uint32_t kThings = us(0x801192CC), kPeople = kThings - 0x2CC, kObject = us(0x80149818), kFrame = us(0x80116B20);
constexpr uint32_t kClock = us(0x801FD012), kMastScore = us(0x801FD014), kNina = us(0x801FD020), kIggy = us(0x801FD024);      /* the contest on the mast: time left; where the two are */
constexpr int kField = 2;

int half(uint32_t at) { return psx_mod_read_half(at); }
bool story(int area, int n) { return psx_mod_read_word(kStory + 4 * (uint32_t)area) >> n & 1; }

int byte(uint32_t at) { return psx_mod_read_byte(at); }

/* Is the contest on the mast on? It is explained while the clock stands at two minutes. The clock stays as it was at the end, and
 * the voyage is on the same map. */
bool on_mast() {
    const int clock = half(kMap) == 0x81F && story(14, 16) && !story(14, 17) ? half(kClock) : 0;
    return clock > 0 && clock < 3600 && psx_mod_read_word(kNina) - kPeople < 0x1000 && psx_mod_read_word(kIggy) - kPeople < 0x1000;
}

/* ---- the most points ---- */
unsigned s_seen = 0;
int s_tell = 0, s_most = 0;
void look() {
    if (s_seen == bof4_options_generation) return;
    s_seen = bof4_options_generation;
    s_tell = bof4_option_index("game.minigames");
    s_most = bof4_option_index("cheats.points");
}

constexpr struct { uint32_t back; int most; } kPays[] = {
    {behind(0x801F110C, 0x80196034), 1000},                                /* the broker in Sarai */
    {behind(0x801F9888, 0x80196034), 1000},                                /* the tavern in Sarai */
    {behind(0x801F95C4, 0x80196034), 1500},                                /* the wheel at the Dam */
    {behind(0x801F2150, 0x80196034), 5300},                                /* the storeroom at the wharf */
    {behind(0x801F0AF8, 0x80196034), 2000},                                /* the herbs in Pabpab */
    {behind(0x801F0A3C, 0x80196034), 4800}, {behind(0x801F09FC, 0x80196034), 480},             /* the raft on Mt. Ryft, and again */
    {behind(0x801F16C4, 0x80196034), 6900}, {behind(0x801F17E0, 0x80196034), 690},             /* the chickens by Pauk, and again as pigs */
};

int add_points(CPUState *cpu) {
    look();
    if (!s_most || (int32_t)cpu->gpr[4] < 0) return 0;
    const uint32_t back = cpu->gpr[31];
    if (back == behind(0x801F0A88, 0x80196034)) {                          /* the crane: a tenth when it was done before */
        const uint32_t score = psx_mod_read_half(kCraneScore);
        cpu->gpr[4] = cpu->gpr[4] == score ? 7000 : 700;
    } else if (back == behind(0x801F5E8C, 0x80196034)) {                   /* the sandflier: what this run is better by than the best one on this way */
        const uint32_t way = 2 * psx_mod_read_word(kRaceWay) + psx_mod_read_word(kRaceWay + 4);
        const int best = way < 6 ? half(kRaceBest + 2 * way) : 10000;
        if (best < 10000 && (int32_t)psx_mod_read_word(kRaceScore) < 10000) {
            psx_mod_write_word(kRaceScore, 10000);     /* it is kept as the best one after this */
            cpu->gpr[4] = (uint32_t)(10000 - best);
        }
    } else {
        for (const auto &p : kPays)
            if (p.back == back && (int32_t)cpu->gpr[4] < p.most) cpu->gpr[4] = (uint32_t)p.most;
    }
    return 0;
}

/* ---- how it is done ---- */
struct How { int map, section, area, from, to; const char *text; };      /* from: this bit of the story is set, to: that one is not; -1: whenever */
constexpr How kHow[] = {
    {0x20E, -1, 0, -1, -1, "Storeroom: jars north, barrels south. Cray pushes, Ershin breaks the old ones. Two minutes is quick."},
    {0x820, -1, 0, -1, -1, "Crane: let go early, it keeps turning a little. One crate on each marked square."},
    {0x41D, -1, 4, 16, 19, "Sand: follow the dog and dig where he stops. What you need lies in the east."},
    {0x433, -1, 3, 8, 9, "Mist: two valves at once. SELECT changes groups. One of you must stand on each switch in turn."},
    {0x823, -1, 0, -1, -1, "Plains: up rides, left and right turn. The camp is in the middle, the ruins are east, Mt. Glom is south."},
    {0x46D, -1, 0, -1, -1, "Raft: keep off the rocks, every lost piece costs points. Floating bags bring some."},
    {0x843, -1, 0, -1, -1, "Pauk: the white ones first. The game ends when the brown one, Tak, is in."},
    {0x81F, -1, 14, 16, 17, "Iggy: he only gives way to a push in the back. Jump on his head, land behind him, turn round and run."},
    {0x101F, -1, 14, 9, 10, "Gate: line up the wagons with the edge of the house's roof. Cray pushes. Then jump off the roof."},
    {0x824, -1, 0, -1, -1, "Sandflier: speed counts most, then jumps over the mounds. You can always come back and do better."},
};
/* A hint that names one or two buttons, by the signs the player sees: they may have changed places. */
const char *said(const char *a, int first, const char *b, int second = -1, const char *c = "") {
    static std::string text;
    const auto name = [](int sign) {
        std::string s = sign < 0 ? "" : bof4_button_name(sign);
        for (char &ch : s) ch = (char)std::toupper((unsigned char)ch);
        return s;
    };
    text = a + name(first) + b + name(second) + c;
    return text.c_str();
}

enum Other { CRANE = 1, MAST = 7, TAVERN = 100, BROKER, WHEEL };
static_assert(kHow[CRANE].map == 0x820 && kHow[MAST].map == 0x81F);
bool plays(int which) { return which == CRANE || which == MAST || which >= TAVERN; }      /* it can play this one itself */

const char *now(int &which) {
    const int map = half(kMap), section = psx_mod_read_byte(kSection), mode = half(kMode);
    if (mode != kField) return which = -2, nullptr;    /* a menu, a fight, a map on its way: the game goes on after it */
    if (psx_mod_read_word(kContestCall) == kContestRuns && psx_mod_read_byte(kContest) - 1u < 15)
        return which = TAVERN, said("Tavern: never the same drink twice in a row. ", 0, " and ", 2, " by turns will do.");
    if (map == 0x1000 && psx_mod_read_word(kBrokerCall) == kBrokerRuns && psx_mod_read_byte(kBroker) == 1)
        return which = BROKER, "Broker: offer 123 zenny, right away. LEFT goes to the next number, UP adds to it.";
    if (map == 0x405 && section == 2 && story(1, 1) && !story(1, 9) && psx_mod_read_byte(kWheel + 4) == 32)
        return which = WHEEL, said("Wheel: at each push circle the direction buttons, evenly. ", 0, " throws the switch.");
    for (int i = 0; i < (int)(sizeof kHow / sizeof *kHow); ++i) {
        const How &h = kHow[i];
        if (h.map == map && (h.section < 0 || h.section == section) && (h.from < 0 || story(h.area, h.from)) && (h.to < 0 || !story(h.area, h.to)))
            return which = i, h.text;
    }
    return which = -1, nullptr;
}

/* ---- playing itself ---- */
enum : uint16_t { UP = 0x10, RIGHT = 0x20, DOWN = 0x40, LEFT = 0x80, TRIANGLE = 0x1000, CIRCLE = 0x2000, CROSS = 0x4000, SQUARE = 0x8000 };      /* as the controller sends them */

struct Hands {
    uint16_t press = 0;
    int hold = 0, rest = 0;                            /* so many steps of the game */
    int n = 0;
    bool turning = false;                              /* the wheel */
    int calm = 0;                                      /* the crane */
    bool waits = false;
    int before = 0;                                    /* the mast: where Iggy was */
} h;

uint16_t tap(uint16_t button, int hold, int rest) { h.hold = hold - 1; h.rest = rest; return h.press = button; }

/* The crane turns about one spot and its arm gets longer and shorter. Both gain 4 of speed with every step a button is held,
 * up to 32, and lose 2 with every step it is not. Which way to push so that it comes to rest nearest to the goal? */
int faster(int v, int way) { return way ? std::clamp(v + 4 * way, -32, 32) : v - std::clamp(v, -2, 2); }
int still_goes(int v) { const int n = std::abs(v) / 2; return n * (n - 1) * (v > 0 ? 1 : -1); }
int push(double at, int speed, double goal) {
    int best = 0;
    double least = 1e9;
    for (const int way : {0, 1, -1}) {
        const int v = faster(speed, way);
        if (const double off = std::fabs(at + v + still_goes(v) - goal); off < least) least = off, best = way;
    }
    return best;
}

uint16_t crane(CPUState *cpu) {
    constexpr double kTurnX = 24, kTurnZ = 21, kHalf = 2048 / 3.14159265358979;       /* half a turn is 2048 */
    if (byte(kThings + 4) != 2 || byte(kThings + 0xA2) >= 10) return 0;
    if (byte(kThings + 0xA0) != 2) { h.waits = false; h.calm = 0; return 0; }        /* it goes down and up again */
    if (h.waits) return 0;
    const int number = byte(kThings + 0xA3) ? 7 + byte(kThings + 0xA2) : 17;        /* it carries a crate: to the next square */
    const uint32_t goal = psx_mod_call_guest(cpu, kObject, cpu->gpr[31], 0, (uint32_t)number, 0, 0);
    const double x = kTurnX - (int16_t)half(goal + 4) / 8.0, z = (int16_t)half(goal + 8) / 8.0 - kTurnZ;
    const double tip_x = kTurnX - (int32_t)psx_mod_read_word(kThings + 0x3B4) / 65536.0, tip_z = (int32_t)psx_mod_read_word(kThings + 0x3BC) / 65536.0 - kTurnZ;
    const int turning = (int16_t)half(kThings + 0x23E), reaching = -(int32_t)psx_mod_read_word(kThings + 0x3C4);
    const int a = push((int16_t)half(kThings + 0xFE), turning, std::atan2(z, x) * kHalf);
    const int b = push(std::hypot(tip_x, tip_z) * 256, reaching, std::hypot(x, z) * 256);
    h.calm = a || b || turning || reaching ? 0 : h.calm + 1;
    if (h.calm > 2) { h.waits = true; return tap(CIRCLE, 2, 2); }
    return (uint16_t)((a > 0 ? RIGHT : a < 0 ? LEFT : 0) | (b > 0 ? DOWN : b < 0 ? UP : 0));
}

/* Iggy only gives way to a push in the back, and he turns round when somebody is behind him; but from a jump on his head he is
 * dizzy. So: jump, land behind him, run at his back. A push carries him 3.4 cells. Near an end of the mast only the push towards
 * that end is any good, and in the middle either is. The mast runs from RIGHT at its low end to LEFT; 0x10000 is a cell. */
uint16_t mast() {
    constexpr int kLow = 0x8000, kHigh = 0xB8000, kPush = 0x36666, kAir = 19;      /* so many steps from the jump to his head */
    const uint32_t me = psx_mod_read_word(kNina), he = psx_mod_read_word(kIggy);
    const int x = (int32_t)psx_mod_read_word(me + 0xC), his = (int32_t)psx_mod_read_word(he + 0xC);
    const int moves = h.before ? his - h.before : 0, way = his > x ? 1 : -1, far = std::abs(his - x), land = his + way * 0x20000;
    const uint16_t to = way > 0 ? LEFT : RIGHT;
    h.before = his;
    if (byte(he + 4) == 6) return 0;                                               /* he falls */
    if (byte(me + 4)) return to;                                                   /* in the air */
    if (byte(he + 0x4D) == (way > 0 ? 7 : 3))
        return his < kLow + kPush && way > 0 || his > kHigh - kPush && way < 0 ? 0 : to | SQUARE;
    if (land <= kLow || land >= kHigh) return to | SQUARE;                         /* no room behind him: let him win some ground */
    constexpr struct { int speed; bool walk, run; } kSpeeds[] = {{0, false, false}, {0x1800, true, false}, {0x2800, true, true}};
    for (const auto &s : kSpeeds) {
        const int is_short = far - kAir * (s.speed - way * moves);                 /* he mostly comes a step nearer meanwhile */
        if (is_short > 0x1999 && is_short < 0xB333) return tap((uint16_t)(CROSS | (s.walk ? to : 0) | (s.run ? SQUARE : 0)), 2, 0);
    }
    return far > 0x26666 ? to : to ^ (LEFT | RIGHT);
}

uint16_t hands(CPUState *cpu) {
    static uint32_t last;
    const uint32_t frame = psx_mod_read_word(kFrame);
    if (frame == last) return h.press;
    last = frame;
    if (h.hold > 0) { --h.hold; return h.press; }
    h.press = 0;
    if (h.rest > 0) { --h.rest; return 0; }
    if (half(kMode) != kField) return 0;
    if (psx_mod_read_word(kContestCall) == kContestRuns && byte(kContest) == 2)      /* never the same drink twice in a row */
        return tap(++h.n & 1 ? CIRCLE : TRIANGLE, 2, 10);
    const int map = half(kMap);
    if (map == 0x1000 && psx_mod_read_word(kBrokerCall) == kBrokerRuns && byte(kBroker) == 1) {
        int missing = 123 - half(kPaid), offer = half(kOffer);
        if (missing <= 0 || offer == missing) return tap(kJapan ? CIRCLE : CROSS, 2, 15);       /* yes */
        for (int i = byte(kDigit); i > 0; --i) missing /= 10, offer /= 10;
        return tap(missing % 10 != offer % 10 ? UP : LEFT, 2, 4);
    }
    if (map == 0x405 && byte(kSection) == 2) {         /* a push is once round the direction buttons */
        const int strength = byte(kWheel + 4);
        if (strength == 32 && story(1, 1) && !story(1, 9)) h.turning = true;
        if (!h.turning) return 0;
        if (byte(kWheel + 6) >= 16 || !strength) { h.turning = false; return tap(CIRCLE, 2, 30); }
        if (!byte(kWheel + 2)) return 0;
        constexpr uint16_t kRound[] = {UP, RIGHT, DOWN, LEFT};
        return h.press = kRound[h.n++ & 3];
    }
    h.turning = false;
    if (on_mast()) return h.press = mast();
    h.before = 0;
    return h.press = map == 0x820 ? crane(cpu) : 0;
}

int s_last = -1;

/* For tests: which game is on, and what is said about it. */
int command(const char *, char *out, int cap) {
    int which = -1;
    const char *text = now(which);
    int n = 0;
    for (const char *p = text ? text : "none"; *p && n + 1 < cap; ++p) out[n++] = *p;
    if (cap > 0) out[n] = 0;
    return 0;
}

struct Register {
    Register() {
        static constexpr uint32_t kAddPointsIs[] = {code(0x80196034, 0, 0x3C028012), code(0x80196034, 1, 0x2445A94C), code(0x80196034, 2, 0x8CA20E18), code(0x80196034, 3, 0x00000000)};
        func_override_add_guarded("bof4.points", kAddPoints, add_points, kAddPointsIs, 4, FO_CREDIT_SELF);
        psx_mod_register_command("bof4.smallgame", command);
    }
} s_register;

}  // namespace

/* What the game that is on wants pressed, as the controller's own bits; 0 for whatever the player presses. */
uint16_t bof4_minigames_press(CPUState *cpu) {
    look();
    return s_tell == 2 ? hands(cpu) : 0;
}

void bof4_minigames_step() {
    look();
    if (s_most && on_mast() && half(psx_mod_read_word(kIggy) + 4) == 6) {      /* he begins to fall: 1,000 for that, 3,000 more within ten seconds */
        psx_mod_write_half(kClock, (uint16_t)std::max(half(kClock), 3301));
        psx_mod_write_word(kMastScore, std::max(psx_mod_read_word(kMastScore), 1000u));
    }
    if (!s_tell) { s_last = -1; return; }
    int which = -1;
    const char *text = now(which);
    if (which == -2) return;
    if (text && which != s_last && !(s_tell == 2 && plays(which))) host_osd_push(text, 12000);
    s_last = which;
}
