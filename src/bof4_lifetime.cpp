/* Lifetime numbers (docs/STATS.md). They only watch the game.
 *
 * The game keeps a few totals in the save itself: fights, enemies defeated, chests, nights, the best combo. A
 * faerie in the village tells them. The others of a save live in 32 bytes of it that no code on the disc uses and that stay
 * empty in a whole game, so they follow the save wherever it goes: other slots, save states and rewinding keep them right by
 * themselves. The numbers of everything ever played are in stats.json beside the game. */
#include "bof4_where.h"
#include "bof4_lifetime.h"
#include "bof4_names.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>

#include "bof4_options.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kMode = us(0x80114850), kFile = us(0x8011C998), kMap = us(0x8011C944), kBlanks = us(0x80176514);
constexpr uint32_t kLogo = 571, kTitle = 572;          /* the files of the logo and the title screen: nobody plays */
constexpr uint32_t kMoney = us(0x8011AD80), kClock = us(0x8011AD90), kStory = us(0x8011B7D0), kAreas = 43;
constexpr uint32_t kFree = us(0x8011B780), kMark = 0x31544C42;             /* our 32 bytes; "BLT1" */
constexpr uint32_t kBattle = us(0x8011DED4), kNumber = kBattle + 0x17, kExp = us(0x8011DF48);      /* phase; which fight of the story, 0: a chance one; what it brings */
constexpr uint32_t kEnemies = us(0x801C6EC0), kEnemy = 0x1C8, kName = 0x9C, kKind = 0x122;
constexpr uint32_t kParty = us(0x801C79B8), kMember = 0x1A4, kWho = 0xA4, kHp = 0xB0, kMostHp = 0xD4;      /* the last two are the enemies' as well */
constexpr uint32_t kLeader = us(0x801172AF), kObjects = us(0x80116FB0), kObject = 0xFC;            /* who walks in front; the cell at +0xE and +0x16 */
constexpr uint32_t kWords = us(0x801B86DC), kWord = us(0x801C3B1D);            /* fishing: the big words on the picture, one step; which one */
constexpr uint32_t kWordsIs[] = {code(0x801B86DC, 0, 0x27BDFFD0), code(0x801B86DC, 1, 0xAFB00018), code(0x801B86DC, 2, 0x00808021), code(0x801B86DC, 3, 0x3C028012)};
enum { FIELD = 2, BATTLE = 5, WON_IT = 7, CATCH = 10 };

/* What is counted. The first ones are ours and kept with the save, `at` and `bytes`: where; the others the game counts. */
enum Number { WON, FLED, BOSSES, TAKEN, FALLEN, FISH, STEPS, EXP, ZENNY, KEPT, LOST = KEPT, FRAMES, OWN, FIGHTS = OWN, KILLS, CHESTS, FOUND, NIGHTS, TOP, HIT = TOP, HITS, COMBO, NUMBERS };
struct Kept { uint8_t at, bytes; };
constexpr Kept kKept[KEPT] = {{4, 2}, {6, 2}, {8, 2}, {10, 2}, {12, 2}, {14, 2}, {16, 4}, {20, 4}, {24, 4}};
constexpr uint32_t kOwn[NUMBERS - OWN] = {us(0x8011B67C), us(0x8011B738), us(0x8011B688), us(0x8011B684), us(0x8011B73C), us(0x8011B760), us(0x8011B694), us(0x8011B734)};      /* totals first, then the best */
constexpr const char *kKeys[NUMBERS] = {"battles_won", "battles_fled", "story_battles_won", "biggest_hit_taken", "knock_outs", "fish_caught", "steps", "experience", "zenny",
                                        "battles_lost", "frames", "battles", "enemies_defeated", "chests", "things_found", "nights", "biggest_hit", "combo_hits", "combo_damage"};

struct Watch {                                         /* an option, read again only after a change */
    const char *id;
    int value = 0;
    unsigned seen = ~0u;
    int now() {
        if (seen != bof4_options_generation) { seen = bof4_options_generation; value = bof4_option_index(id); }
        return value;
    }
};
Watch s_stats{"game.stats"};

std::mutex s_lock;
uint64_t s_all[NUMBERS];
uint32_t s_kills[256];
std::string s_names[256];
bool s_read = false, s_changed = false;

int byte(uint32_t at) { return psx_mod_read_byte(at); }
int half(uint32_t at) { return psx_mod_read_half(at); }
uint32_t word(uint32_t at) { return psx_mod_read_word(at); }
uint32_t own(int n) { return n == HITS ? (uint32_t)byte(kOwn[n - OWN]) : word(kOwn[n - OWN]); }

/* --- the file ----------------------------------------------------------------------------------------------------- */
void read_file() {
    if (s_read) return;
    s_read = true;
    std::ifstream in(std::filesystem::u8path(std::string(bof4_folder()) + "stats.json"));
    std::string line;
    while (std::getline(in, line)) {
        const auto a = line.find('"'), b = line.find("\": ");
        if (a == std::string::npos || b == std::string::npos) continue;
        const std::string key = line.substr(a + 1, b - a - 1);
        const uint64_t value = std::strtoull(line.c_str() + b + 3, nullptr, 10);
        for (int i = 0; i < NUMBERS; ++i) if (key == kKeys[i]) s_all[i] = value;
        if (key.rfind("enemy ", 0) == 0 && key.size() > 9) {
            const int n = (int)std::strtol(key.substr(6, 2).c_str(), nullptr, 16) & 255;
            s_kills[n] = (uint32_t)value;
            s_names[n] = key.substr(9);
        }
    }
}
void write_file() {
    if (!s_changed) return;
    s_changed = false;
    std::ostringstream out;
    out << "{";
    for (int i = 0; i < NUMBERS; ++i) out << (i ? ",\n  \"" : "\n  \"") << kKeys[i] << "\": " << s_all[i];
    for (int i = 0; i < 256; ++i) {
        char number[4];
        std::snprintf(number, sizeof number, "%02X", i);
        if (s_kills[i]) out << ",\n  \"enemy " << number << ' ' << s_names[i] << "\": " << s_kills[i];
    }
    out << "\n}\n";
    bof4_write_file("stats.json", out.str());
}

/* --- counting ------------------------------------------------------------------------------------------------------ */
uint32_t kept(int n) {
    if (word(kFree) != kMark) return 0;
    return kKept[n].bytes == 2 ? (uint32_t)half(kFree + kKept[n].at) : word(kFree + kKept[n].at);
}
void keep(int n, uint64_t value) {
    if (word(kFree) != kMark) {
        psx_mod_write_word(kFree, kMark);
        for (uint32_t i = 4; i < 0x20; i += 4) psx_mod_write_word(kFree + i, 0);
    }
    if (kKept[n].bytes == 2) psx_mod_write_half(kFree + kKept[n].at, (uint16_t)std::min<uint64_t>(value, 0xFFFF));
    else psx_mod_write_word(kFree + kKept[n].at, (uint32_t)std::min<uint64_t>(value, 0xFFFFFFFFu));
}
void add(int n, uint32_t by) {
    if (!s_stats.now() || !by) return;
    s_all[n] += by; s_changed = true;
    if (n < KEPT) keep(n, (uint64_t)kept(n) + by);
}
void most(int n, uint32_t value) {
    if (!s_stats.now()) return;
    if (value > s_all[n]) { s_all[n] = value; s_changed = true; }
    if (n < KEPT && value > kept(n)) keep(n, value);
}

struct Fighter { bool here = false; int who = 0; uint32_t hp = 0, max = 0; };
struct Fight {
    bool on = false, won = false;
    Fighter enemy[6], friends[6];
    uint32_t exp = 0;
    int number = 0;
} s_fight;

std::string name(uint32_t at) {
    std::string s;
    for (uint32_t i = 0; i < 8; ++i) {
        const int c = byte(at + i);
        if (c < 32 || c > 126) break;
        if (c != '"' && c != '\\') s += (char)c;
    }
    return s;
}
void fight_step() {
    if (const int number = byte(kNumber); number && number < 64) s_fight.number = number;
    const int phase = byte(kBattle);
    if (!phase) return;                                /* not ready: what stands there is from the last one */
    s_fight.on = true;
    if (phase == WON_IT) { s_fight.won = true; s_fight.exp = std::max(s_fight.exp, word(kExp)); }
    const auto look = [](uint32_t at, uint32_t who) { Fighter f; f.here = byte(at) & 1; f.who = byte(at + who); f.hp = word(at + kHp); f.max = word(at + kMostHp); return f; };
    for (uint32_t i = 0; i < 6; ++i) {
        const uint32_t at = kEnemies + i * kEnemy;
        Fighter &f = s_fight.enemy[i];
        const Fighter now = look(at, kKind);
        if (now.here && f.here && now.who == f.who && now.max == f.max && f.hp && !now.hp && s_stats.now()) {
            ++s_kills[now.who]; s_changed = true;
#ifdef BOF4_JAPAN
            const std::string is = bof4_foe(now.who);
#else
            const std::string is = name(at + kName);
#endif
            if (!is.empty()) s_names[now.who] = is;
        }
        f = now;
    }
    for (uint32_t i = 0; i < 6; ++i) {
        Fighter &f = s_fight.friends[i];
        const Fighter now = look(kParty + i * kMember, kWho);
        if (now.here && f.here && now.who == f.who && now.max == f.max && now.hp < f.hp) {      /* another maximum: a dragon, or a dragon no more */
            most(TAKEN, f.hp - now.hp);
            if (!now.hp) add(FALLEN, 1);
        }
        f = now;
    }
}
void fight_over(bool lost) {
    if (s_fight.won) { add(WON, 1); add(EXP, s_fight.exp); }
    else if (lost) add(LOST, 1);
    else if (!s_fight.number) add(FLED, 1);            /* one of the story can end in its own way */
    if (s_fight.number && !lost) {
        if (s_fight.won) add(BOSSES, 1);
        char event[16];
        std::snprintf(event, sizeof event, "boss:%d", s_fight.number);
        bof4_timer_event(event);
    }
    s_fight = Fight{};
    write_file();
}

bool s_playing = false;
uint32_t s_blanks = 0, s_own[TOP - OWN], s_story[kAreas], s_money = 0, s_since = 0;
int s_map = -1, s_x = 0, s_z = 0;

void look_again() {                                    /* another moment of the game: nothing in between happened */
    s_fight = Fight{};
    s_map = -1;
    for (int i = OWN; i < TOP; ++i) s_own[i - OWN] = own(i);
    for (uint32_t i = 0; i < kAreas; ++i) s_story[i] = word(kStory + 4 * i);
    s_money = word(kMoney);
}

/* Whatever makes the game easier makes a run practice. */
bool helped() {
    static unsigned seen = ~0u;
    static bool any = false;
    if (seen == bof4_options_generation) return any;
    seen = bof4_options_generation;
    any = !std::strcmp(bof4_option_get("game.minigames"), "auto") || bof4_option_index("comfort.shift") > 0 || bof4_option_index("comfort.masters") > 0;
    for (int i = 0; i < bof4_option_count(); ++i)
        if (const Bof4Option *o = bof4_option(i); o->own && !std::strcmp(bof4_page_label(o->page), "Cheats") && std::strcmp(bof4_option_get(o->id), o->def)) any = true;
    return any;
}

int big_word(CPUState *cpu) {
    if (!byte(cpu->gpr[4] + 7) && (byte(kWord) & 15) == CATCH) { std::lock_guard<std::mutex> lock(s_lock); add(FISH, 1); }
    return 0;
}
struct Register { Register() { func_override_add_guarded("bof4.stats.fish", kWords, big_word, kWordsIs, 4, FO_CREDIT_SELF); } } s_register;

uint32_t of_save(int n) { return n < KEPT ? kept(n) : n >= OWN ? own(n) : 0; }

int test(const char *, char *reply, int cap) {
    std::lock_guard<std::mutex> lock(s_lock);
    std::ostringstream out;
    for (int i = 0; i < NUMBERS; ++i) out << kKeys[i] << ' ' << of_save(i) << ' ' << s_all[i] << ", ";
    std::snprintf(reply, (size_t)cap, "%s%s", out.str().c_str(), bof4_timer_state().c_str());
    return 0;
}
[[maybe_unused]] const int s_command = psx_mod_register_command("bof4.stats", test);

std::string amount(uint64_t v) {
    std::string s = std::to_string(v);
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ",");
    return s;
}
std::string hours(uint64_t minutes) {
    char text[32];
    std::snprintf(text, sizeof text, "%lluh %02llum", (unsigned long long)(minutes / 60), (unsigned long long)(minutes % 60));
    return text;
}

}  // namespace

bool bof4_write_file(const std::string &name, const std::string &text) {
    namespace fs = std::filesystem;
    const std::string folder = bof4_folder();
    const fs::path path = fs::u8path(folder + name), next = fs::u8path(folder + name + ".new");
    std::error_code e;
    fs::create_directories(path.parent_path(), e);
    { std::ofstream file(next, std::ios::binary); file << text; if (!file.good()) return false; }
    if (fs::exists(path, e)) { const fs::path old = fs::u8path(folder + name + ".bak"); fs::remove(old, e); fs::rename(path, old, e); }
    fs::rename(next, path, e);
    return !e;
}

void bof4_lifetime_step() {
    bof4_timer_apply();
    if (!s_stats.now() && !bof4_timer_on()) { s_playing = false; return; }
    const int mode = half(kMode), file = half(kFile);
    const uint32_t blanks = word(kBlanks), passed = blanks - s_blanks;
    s_blanks = blanks;
    std::lock_guard<std::mutex> lock(s_lock);
    read_file();
    if (!mode || file == kLogo || file == kTitle) {
        if (s_playing && s_fight.on) fight_over(true);   /* from a battle to the title */
        s_playing = false;
        return;
    }
    if (!s_playing) {
        if (mode != FIELD && mode != BATTLE) return;
        s_playing = true;
        look_again();
        bof4_timer_started(!word(kClock) && !byte(kClock + 4) && byte(kClock + 5) < 5);     /* hours, minutes, seconds */
        return;
    }
    if (passed > 900) { look_again(); bof4_timer_jump(); return; }      /* the console's own count went back, or far ahead */
    if (passed) {
        if (helped()) bof4_timer_jump();
        add(FRAMES, passed);
        bof4_timer_frames(passed);
        s_since += passed;
        if (s_since > 3600) { s_since = 0; write_file(); }
    }
    if (mode == BATTLE) { fight_step(); return; }
    if (s_fight.on) fight_over(false);
    s_fight.number = 0;
    for (int i = OWN; i < TOP; ++i) {
        const uint32_t now = own(i), was = s_own[i - OWN];
        if (now > was) add(i, now - was);
        s_own[i - OWN] = now;
    }
    for (int i = TOP; i < NUMBERS; ++i) most(i, own(i));
    if (const uint32_t money = word(kMoney); money != s_money) { if (money > s_money) add(ZENNY, money - s_money); s_money = money; }
    char event[24];
    for (uint32_t i = 0; i < kAreas; ++i) {
        const uint32_t now = word(kStory + 4 * i), fresh = now & ~s_story[i];
        for (uint32_t b = 0; fresh >> b; ++b) {
            if (fresh >> b & 1) { std::snprintf(event, sizeof event, "flag:%u.%u", i, b); bof4_timer_event(event); }
            if (b == 31) break;
        }
        s_story[i] = now;
    }
    const int map = half(kMap);
    if (map != s_map) std::snprintf(event, sizeof event, "map:%X", map), bof4_timer_event(event);
    if (mode != FIELD) { s_map = map; return; }
    const uint32_t leader = kObjects + kObject * (uint32_t)std::min(byte(kLeader), 7);
    const int x = half(leader + 0xE), z = half(leader + 0x16);
    if (map == s_map && (x != s_x || z != s_z)) add(STEPS, 1);
    s_map = map; s_x = x; s_z = z;
}

void bof4_lifetime_close() { bof4_timer_close(); std::lock_guard<std::mutex> lock(s_lock); write_file(); }
bool bof4_stats_page_on() { return s_stats.now() || bof4_timer_on(); }

std::vector<Bof4GuideRow> bof4_stats_rows(int list) {
    if (list == 2) return bof4_timer_rows();
    std::vector<Bof4GuideRow> rows;
    const auto row = [&](const std::string &label, const std::string &value, const std::string &help) -> Bof4GuideRow & {
        rows.push_back({label, value, help}); return rows.back();
    };
    if (list == 0 && bof4_timer_on()) row("This run", bof4_timer_state(), "The splits of the run, with the best run beside them.").open = 2;
    if (!s_stats.now()) return rows;
    std::lock_guard<std::mutex> lock(s_lock);
    read_file();
    if (list == 1) {
        std::vector<int> order;
        for (int i = 0; i < 256; ++i) if (s_kills[i]) order.push_back(i);
        std::sort(order.begin(), order.end(), [](int a, int b) { return s_kills[a] != s_kills[b] ? s_kills[a] > s_kills[b] : a < b; });
        for (const int i : order) row(s_names[i].empty() ? "?" : s_names[i], amount(s_kills[i]), "");
        return rows;
    }
    Bof4GuideRow &head = row("", "all play", "");
    head.middle = "this save"; head.live = false;
    static const struct { int n; const char *label, *help; } kRows[] = {
        {FRAMES, "Time played", ""}, {FIGHTS, "Battles", ""}, {WON, "  won", ""}, {BOSSES, "  won in the story", "The fights that belong to the story."}, {FLED, "  escaped", ""},
        {LOST, "  lost", "After a lost battle the game goes back to the title, so a save never knows of it."}, {KILLS, "Enemies defeated", "Which ones, the most often defeated first."},
        {HIT, "Biggest hit", "The most damage in one blow."}, {HITS, "Longest combo", "Hits in one combo. The game only counts it when a combo ends."}, {COMBO, "Strongest combo", "Damage of one combo."},
        {TAKEN, "Biggest hit taken", ""}, {FALLEN, "Knock-outs", ""}, {EXP, "Experience won", ""}, {ZENNY, "Zenny earned", ""}, {STEPS, "Steps", ""},
        {CHESTS, "Chests opened", ""}, {FOUND, "Things found", "In cupboards, barrels and other places without a chest."}, {NIGHTS, "Nights rested", "At an inn or in the tent."}, {FISH, "Fish caught", ""}};
    for (const auto &k : kRows) {
        Bof4GuideRow &r = row(k.label, k.n == FRAMES ? hours(s_all[k.n] / 3600) : amount(s_all[k.n]), k.help);
        r.middle = !s_playing || k.n == LOST ? "-" : k.n == FRAMES ? hours(60ull * word(kClock) + (unsigned)byte(kClock + 4)) : amount(of_save(k.n));
        if (k.n == KILLS) r.open = 1;
    }
    return rows;
}
