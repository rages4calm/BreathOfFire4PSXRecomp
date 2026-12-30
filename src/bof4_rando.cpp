/* The randomizer in the game. Which thing lies where is settled before main() from the seed; the game is only told when it is
 * about to use something: a chest, a hiding place, a shop, the enemies of a battle, a level or a lesson. Every seed has a save
 * folder of its own. */
#include "bof4_where.h"
#include "bof4_rando.h"
#include "bof4_auto.h"
#include "bof4_ap.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <sstream>
#include <vector>

#include "bof4_options.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"
#include "psx_player_file.h"
#include "psx_sdl.h"
#include "savestate.h"
#include "start_refusal.h"

namespace {
/* A chest is one of the 24 people of a map: 200 bytes each, +8 its number, +9 kind, +10 which, +11 how many, or an amount at +10. */
constexpr uint32_t kChest = us(0x801D3944), kPeople = us(0x801172B0), kPerson = 200;
constexpr uint32_t kChestIs[] = {code(0x801D3944, 0, 0x27BDFFD0), code(0x801D3944, 1, 0xAFB3001C), code(0x801D3944, 2, 0x00809821), code(0x801D3944, 3, 0xAFBF002C)};
constexpr uint32_t kSpot = us(0x801D29F8);                  /* the party searches a hiding place: its record is at +0xDC of the first argument */
constexpr uint32_t kSpotIs[] = {code(0x801D29F8, 0, 0x27BDFFD8), code(0x801D29F8, 1, 0x3C028011), code(0x801D29F8, 2, 0xAFB40020), code(0x801D29F8, 3, 0x24544800)};
constexpr uint32_t kGoods = us(0x801AF694), kShops = us(0x801AF9A8);            /* a shop puts out what it sells */
constexpr uint32_t kGoodsIs[] = {code(0x801AF694, 0, 0x3C028012), code(0x801AF694, 1, 0x3C04801F), code(0x801AF694, 2, 0x24848AA8), code(0x801AF694, 3, 0x9043A909)};
constexpr uint32_t kFight = us(0x801B9858), kEnemies = us(0x801F5800);          /* a battle picks who stands there */
constexpr uint32_t kFightIs[] = {code(0x801B9858, 0, 0x27BDFFE8), code(0x801B9858, 1, 0x3C028012), code(0x801B9858, 2, 0x2442DED4), code(0x801B9858, 3, 0xAFBF0010)};
constexpr uint32_t kFoe = 0x108;
constexpr uint32_t kLevelUp = us(0x80196EB8), kErshinWakes = us(0x80197464), kLevels = us(0x8019BBF8);
constexpr uint32_t kLevelUpIs[] = {code(0x80196EB8, 0, 0x27BDFFB8), code(0x80196EB8, 1, 0xAFB10024), code(0x80196EB8, 2, 0x00A08821), code(0x80196EB8, 3, 0xA3A40010)};
constexpr uint32_t kErshinIs[] = {code(0x80197464, 0, 0x3C028012), code(0x80197464, 1, 0x2447AC44), code(0x80197464, 2, 0x94E2000A), code(0x80197464, 3, 0x00000000)};
constexpr uint32_t kMasterCode = us(0x800F886C), kLessons = us(0x800F9684);     /* in every map with a master: 24 bytes each, lessons as (kind, which) from +12 */
constexpr uint32_t kMasterIs[] = {code(0x800F886C, 0, 0x3C028010), code(0x800F886C, 1, 0xAC4497D0), code(0x800F886C, 2, 0x90830004), code(0x800F886C, 3, 0x00000000)};
constexpr uint32_t kNames = us(0x80021800), kMode = us(0x80114850);
constexpr int kField = 2, kSkill = 4, kMoney = 255;

struct Session {
    bool on = false, fresh = false;                     /* fresh: made up at this start, still to be written down */
    std::string seed, hash;
    Bof4RandoChoice choice;
    uint64_t key = 0;
    std::vector<Bof4Thing> things;
    std::vector<Bof4Foe> foes;
    std::vector<uint8_t> goods, lessons, spells, tracks;
    int chest[256], hidden[256];                        /* number -> place, -1 */
};
Session &session() { static Session s; return s; }

int byte(uint32_t at) { return psx_mod_read_byte(at); }
void put(uint32_t at, int value) { if (byte(at) != value) psx_mod_write_byte(at, (uint8_t)value); }
bool memory(uint32_t at) { return at >= 0x80010000 && at < 0x80200000; }

std::filesystem::path in_folder(const std::string &name) { return std::filesystem::u8path(std::string(bof4_folder()) + name); }

/* Fresh seeds are eight letters and digits: short enough to read out to a friend. */
std::string fresh_seed() {
    std::random_device device;
    const uint64_t bits = (uint64_t)device() << 32 ^ device() ^ (uint64_t)std::chrono::high_resolution_clock::now().time_since_epoch().count();
    return bof4_rando_hash(bits * 0x9E3779B97F4A7C15u >> 7);
}

/* The save folder of this seed; empty: the ordinary one. Made at first use: this runs before main(). */
std::string &our_folder() { static std::string folder; return folder; }

/* [memcard] dir of settings.toml: the toolkit keeps cards and save states there. Everything else in the file stays as it is.
 * False when that did not work. */
bool save_folder(const std::string &asked) {
    const std::string sub = kJapan ? BOF4_REGION : asked;
    const auto path = in_folder("settings.toml");
    std::string all;
    if (const auto found = psx::read_player_file(path, all); found != psx::PlayerFile::Read) return found == psx::PlayerFile::Missing && asked.empty();
    std::vector<std::string> lines;
    std::istringstream in(all);
    for (std::string line; std::getline(in, line);) { if (!line.empty() && line.back() == '\r') line.pop_back(); lines.push_back(line); }
    const auto text = [](const std::string &s) { const auto a = s.find_first_not_of(" \t"); return a == std::string::npos ? std::string() : s.substr(a); };
    int section = -1, row = -1;
    bool inside = false;
    for (int i = 0; i < (int)lines.size(); ++i) {
        const std::string line = text(lines[(size_t)i]);
        if (!line.empty() && line[0] == '[') { inside = line.rfind("[memcard]", 0) == 0; if (inside) section = i; }
        else if (inside && line.rfind("dir", 0) == 0 && text(line.substr(3)).rfind("=", 0) == 0) row = i;
    }
    std::string dir;
    char quote = '"';
    if (row >= 0) {
        const std::string &line = lines[(size_t)row];
        const auto a = line.find_first_of("\"'"), b = a == std::string::npos ? a : line.find(line[a], a + 1);
        if (b == std::string::npos) return false;           /* written in a way this does not know: leave it */
        quote = line[a];
        dir = line.substr(a + 1, b - a - 1);
    }
    const std::string before = dir;
    our_folder().clear();
    for (const std::string own : {"/rando/", "/ap/"})
        if (const auto mark = dir.rfind(own); mark != std::string::npos && dir.find('/', mark + own.size()) == std::string::npos) dir.erase(mark);
    /* Save states are named after the place where the program starts and the cards look the same in both games: the Japanese one has a folder of its own. */
    if (const auto mark = dir.rfind("/japan"); mark != std::string::npos && mark + 6 == dir.size()) dir.erase(mark);
    if (kJapan)
        if (const auto mark = dir.rfind("/hacks/"); mark != std::string::npos && dir.find('/', mark + 7) == std::string::npos) dir.erase(mark);
    if (!sub.empty()) dir = (dir.empty() ? "saves" : dir) + "/" + sub;
    if (dir == before || (before.empty() && dir == "saves")) { our_folder() = sub; return true; }
    if (dir == "saves" && sub.empty()) { if (row >= 0) lines.erase(lines.begin() + row); }
    else {
        const std::string line = std::string("dir = ") + quote + dir + quote;
        if (row >= 0) lines[(size_t)row] = line;
        else if (section >= 0) lines.insert(lines.begin() + section + 1, line);
        else { lines.push_back("[memcard]"); lines.push_back(line); }
    }
    all.clear();
    for (const auto &line : lines) all += line + "\n";
    if (!psx::write_player_file(path, all)) return false;
    our_folder() = sub;
    return true;
}

/* The toolkit reads settings.toml for itself, later. When it could not, it took the ordinary save folder; and a file that
 * nobody can change still names the folder of another seed. Better no game than one that saves over the saves of another. */
void check_save_folder() {
    std::string root = savestate_root_dir();
    std::replace(root.begin(), root.end(), '\\', '/');
    while (!root.empty() && root.back() == '/') root.pop_back();
    if (root.empty() || bof4_started_with("--memcard-dir")) return;
    const auto last = root.rfind('/'), above = last && last != std::string::npos ? root.rfind('/', last - 1) : last;
    std::string taken = above == std::string::npos ? "" : root.substr(above + 1);
    const bool seed = taken.rfind("rando/", 0) == 0 && taken.size() == 6 + 8, room = taken.rfind("ap/", 0) == 0 && taken.find('-') != std::string::npos;
    if (!seed && !room) taken = root.size() > 6 && root.compare(root.size() - 6, 6, "/japan") == 0 ? "japan" : "";
    if (taken == our_folder()) return;
    const char *title = "Breath of Fire IV", *text =
        "The game was closed to keep your saves safe.\n\n"
        "It was about to save among the saves of another game, because the save folder could not be read from settings.toml or not be changed there.\n\n"
        "Start it again. If this comes back, close other programs that use that file, or take away its write protection.";
    psx_start_refusal_set("foreign_saves", title, text);
    std::fprintf(stderr, "[rando] %s\n[rando] saves in \"%s\", wanted \"%s\"\n", text, taken.c_str(), our_folder().c_str());
    if (std::getenv("BOF4_NO_BOXES") == nullptr) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, title, text, nullptr);
    bof4_auto_stop();
    SDL_Event quit{};
    quit.type = SDL_QUIT;
    SDL_PushEvent(&quit);
}

/* seed.txt: what lies where in this seed. It is written once and read ever after, so an update of the game never moves
 * anything in a game that has begun. */
struct Line { std::string what; std::vector<int> n; };
std::vector<Line> written(const Session &s) {
    std::vector<Line> out;
    const auto &places = bof4_rando_places();
    for (size_t i = 0; i < places.size(); ++i) out.push_back({places[i].hidden ? "hidden" : "chest", {places[i].number, s.things[i].kind, s.things[i].which, s.things[i].many}});
    for (const Bof4Foe &f : s.foes) out.push_back({"foe", {f.number, (int)f.health, f.things[0].kind, f.things[0].which, f.things[1].kind, f.things[1].which}});
    for (int shop = 0; shop < kRandoShops; ++shop) {
        const uint8_t *const row = &s.goods[(size_t)(shop * kRandoShopSize)];
        Line line{"shop", {shop}};
        for (int i = 0; i < 2 * row[0]; ++i) line.n.push_back(row[2 + i]);
        out.push_back(std::move(line));
    }
    for (const int skill : bof4_rando_lesson_list()) out.push_back({"lesson", {skill, s.lessons[(size_t)skill]}});
    const auto &learned = bof4_rando_learned();
    for (size_t i = 0; i < learned.size(); ++i) out.push_back({"level", {learned[i].who, learned[i].level, learned[i].woken, s.spells[i]}});
    for (const bool fights : {true, false}) for (const int track : bof4_rando_track_list(fights)) out.push_back({"song", {track, s.tracks[(size_t)track]}});
    return out;
}
bool read_placement(Session &s, const std::filesystem::path &path) {
    std::ifstream in(path);
    std::string line;
    if (!std::getline(in, line) || line.rfind("BOF4RANDO/", 0) != 0) return false;
    std::map<std::string, size_t> count, whole;
    for (const Line &l : written(s)) ++whole[l.what];
    const auto &learned = bof4_rando_learned();
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string what;
        if (!(words >> what) || what[0] == '#') continue;
        std::vector<int> n;
        for (int v; words >> v;) n.push_back(v);
        const auto small = [&](size_t from) { for (size_t i = from; i < n.size(); ++i) if (n[i] < 0 || n[i] > 255) return false; return true; };
        bool good = false;
        if (n.empty()) return false;
        if ((what == "chest" || what == "hidden") && n.size() == 4 && small(0)) {
            const int at = (what == "chest" ? s.chest : s.hidden)[n[0]];
            if ((good = at >= 0)) s.things[(size_t)at] = {(uint8_t)n[1], (uint8_t)n[2], (uint8_t)n[3]};
        } else if (what == "foe" && n.size() == 6 && small(2)) {
            for (Bof4Foe &f : s.foes)
                if (f.number == n[0] && (int)f.health == n[1]) { f.things[0] = {(uint8_t)n[2], (uint8_t)n[3], 1}; f.things[1] = {(uint8_t)n[4], (uint8_t)n[5], 1}; good = true; }
        } else if (what == "shop" && n[0] >= 0 && n[0] < kRandoShops && small(0)) {
            uint8_t *const row = &s.goods[(size_t)(n[0] * kRandoShopSize)];
            if ((good = n.size() == 1 + 2 * (size_t)row[0])) for (size_t i = 1; i < n.size(); ++i) row[1 + i] = (uint8_t)n[i];
        } else if (what == "lesson" && n.size() == 2 && small(0)) { s.lessons[(size_t)n[0]] = (uint8_t)n[1]; good = true; }
        else if (what == "song" && n.size() == 2 && small(0)) { s.tracks[(size_t)n[0]] = (uint8_t)n[1]; good = true; }
        else if (what == "level" && n.size() == 4 && small(0)) {
            for (size_t i = 0; i < learned.size(); ++i)
                if (learned[i].who == n[0] && learned[i].level == n[1] && learned[i].woken == n[2]) { s.spells[i] = (uint8_t)n[3]; good = true; }
        }
        if (good) ++count[what];
    }
    return count == whole;
}
void write_placement(const Session &s, const std::filesystem::path &path) {
    std::string out = BOF4_RANDO_GENERATOR " " + s.hash + "\n# What lies where in this seed. Do not change it: the game reads it at every start.\n";
    for (const Line &l : written(s)) {
        out += l.what;
        for (const int n : l.n) out += " " + std::to_string(n);
        out += "\n";
    }
    psx::write_player_file(path, out);
}

/* ---- what the game is told ---- */
int open_chest(CPUState *cpu) {
    const Session &s = session();
    const uint32_t at = kPeople + kPerson * (uint32_t)(int8_t)byte(cpu->gpr[4] + 9);
    if (!memory(at)) return 0;
    if (bof4_ap_place(false, byte(at + 8))) {           /* one plain thing, whose name Archipelago fills in */
        put(at + 9, 0); put(at + 10, 1); put(at + 11, 1);
        return bof4_ap_open(cpu, false, byte(at + 8), at + 11);
    }
    if (!s.on) return 0;
    if (const int place = s.chest[byte(at + 8)]; place >= 0) {
        const Bof4Thing &t = s.things[(size_t)place];
        put(at + 9, t.kind); put(at + 10, t.which); put(at + 11, t.many);
    }
    return 0;
}
/* +4 kind and which, or an amount of money; +6 number; +7 what it is in the upper half, 0 a thing, 1 money, and how many below. */
int search(CPUState *cpu) {
    const Session &s = session();
    const uint32_t at = psx_mod_read_word(cpu->gpr[4] + 0xDC);
    if (!memory(at) || byte(at + 7) >= 0x20) return 0;
    if (bof4_ap_place(true, byte(at + 6))) {
        put(at + 4, 0); put(at + 5, 1); put(at + 7, 1);
        return bof4_ap_open(cpu, true, byte(at + 6), at + 7);
    }
    if (!s.on) return 0;
    if (const int place = s.hidden[byte(at + 6)]; place >= 0) {
        const Bof4Thing &t = s.things[(size_t)place];
        const bool money = t.kind == kMoney;
        put(at + 4, money ? t.which : t.kind); put(at + 5, money ? t.many : t.which); put(at + 7, money ? 0x10 : t.many);
    }
    return 0;
}
int put_out(CPUState *) {
    const Session &s = session();
    if (s.on && s.choice.shops) for (uint32_t i = 0; i < s.goods.size(); ++i) put(kShops + i, s.goods[i]);
    return 0;
}
int fight(CPUState *) {
    const Session &s = session();
    if (!s.on) return 0;
    if (s.choice.drops)
        for (uint32_t i = 0; i < 8; ++i) {
            const uint32_t at = kEnemies + 0xA0 + kFoe * i, health = psx_mod_read_word(at + 0x28);
            const int number = psx_mod_read_half(at + 8);
            for (const Bof4Foe &f : s.foes)
                if (f.number == number && f.health == health)
                    for (uint32_t t = 0; t < 2; ++t) { put(at + 0x38 + 4 * t, f.things[t].which); put(at + 0x39 + 4 * t, f.things[t].kind); }
        }
    if (s.choice.groups) {
        uint8_t groups[kRandoGroups * kRandoGroupSize];
        for (uint32_t i = 0; i < sizeof groups; ++i) groups[i] = psx_mod_read_byte(kEnemies + i);
        /* The game may use the same copy for the next battle too: groups that have been mixed are not in the list. */
        if (bof4_rando_original_groups(groups) && bof4_rando_groups(s.key, s.choice, groups)) for (uint32_t i = 0; i < sizeof groups; ++i) put(kEnemies + i, groups[i]);
    }
    return 0;
}
int levels(CPUState *) {
    const Session &s = session();
    if (!s.on || !s.choice.spells) return 0;
    const auto &learned = bof4_rando_learned();
    for (size_t i = 0; i < learned.size(); ++i) put(kLevels + 800u * learned[i].who + 8u * learned[i].level + 6 + learned[i].woken, s.spells[i]);
    return 0;
}
/* The masters' table is part of the map's own code. */
void lessons() {
    const Session &s = session();
    if (!s.on || !s.choice.masters) return;
    for (uint32_t i = 0; i < 4; ++i) if (psx_mod_read_word(kMasterCode + 4 * i) != kMasterIs[i]) return;
    static const uint8_t kTeach[13][4] = {{}, {0x99, 0x9B, 0x59, 0x9F}, {0x80, 0x81, 0x7F, 0x8D}, {0x5C, 0x82, 0x83, 0x57}, {0x69, 0x71, 0x6E}, {0x93, 0x91, 0x92, 0x94}, {},
        {0x78, 0x8B}, {0x79, 0x58, 0x5A}, {0x89, 0x6B, 0x56, 0x6F}, {0x6C, 0x88, 0x6A, 0x77}, {0x68, 0x70, 0x9D, 0x9E}, {0x7B, 0x7A, 0x96}};
    for (uint32_t master = 1; master < 13; ++master)
        for (uint32_t i = 0; i < 4 && kTeach[master][i]; ++i)
            if (const uint32_t at = kLessons + 24 * master + 12 + 2 * i; byte(at) == kSkill) put(at + 1, s.lessons[kTeach[master][i]]);
}

struct Register {
    Register() {
        func_override_add_guarded("bof4.rando.chest", kChest, open_chest, kChestIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.rando.hidden", kSpot, search, kSpotIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.rando.shop", kGoods, put_out, kGoodsIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.rando.fight", kFight, fight, kFightIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.rando.level", kLevelUp, levels, kLevelUpIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.rando.ershin", kErshinWakes, levels, kErshinIs, 4, FO_CREDIT_SELF);
    }
} s_register;

/* ---- the spoiler file ---- */
/* Whichever language is in the player's game. */
std::string name(int kind, int which) {
    const uint32_t list = kNames + psx_mod_read_word(kNames + 4 * (uint32_t)kind);
    std::string out;
    if (list >> 24 != 0x80) return out;
    const uint32_t at = list + psx_mod_read_half(list + 2 * (uint32_t)which);
    for (uint32_t i = 0; i < 24; ++i) {
        const int c = byte(at + i);
        if (!c) break;
        if (c >= 32 && c < 127) out += (char)c;
    }
    return out;
}
void spoil() {
    const Session &s = session();
    std::string out = "Breath of Fire IV, seed " + s.seed + " (" + s.hash + ")\n\n";
    const auto &places = bof4_rando_places();
    std::vector<std::string> towns;
    for (const Bof4Place &p : places) if (const std::string town = bof4_rando_map(p.map); std::find(towns.begin(), towns.end(), town) == towns.end()) towns.push_back(town);
    std::sort(towns.begin(), towns.end());
    for (const std::string &town : towns) {
        out += town + "\n";
        for (size_t i = 0; i < places.size(); ++i) {
            if (town != bof4_rando_map(places[i].map)) continue;
            const Bof4Thing &t = s.things[i];
            out += (places[i].hidden ? "  hidden: " : "  chest:  ") + (t.kind == kMoney ? std::to_string(t.which | t.many << 8) + " zenny" : name(t.kind, t.which) + (t.many > 1 ? " x" + std::to_string(t.many) : "")) + "\n";
        }
    }
    if (s.choice.spells) {
        static const char *const who[] = {"Ryu", "Nina", "Cray", "Scias", "Ursula", "Ershin", "Fou-Lu"};
        out += "\nWhat they learn, by level\n";
        const auto &learned = bof4_rando_learned();
        for (size_t i = 0; i < learned.size(); ++i)
            out += (!i || learned[i].who != learned[i - 1].who ? (i ? "\n  " : "  ") + std::string(who[learned[i].who]) + ": " : ", ") + name(kSkill, s.spells[i]) + " " + std::to_string(learned[i].level);
        out += "\n";
    }
    if (s.choice.masters) {
        out += "\nWhat the masters teach, in the original and here\n";
        for (const int skill : bof4_rando_lesson_list()) out += "  " + name(kSkill, skill) + ": " + name(kSkill, s.lessons[(size_t)skill]) + "\n";
    }
    if (s.choice.shops) {
        out += "\nWhat the shops sell, in the original and here\n";
        for (int shop = 0; shop < kRandoShops; ++shop) {
            if (bof4_rando_shop_stays(shop)) continue;
            std::string lists[2];
            for (int side = 0; side < 2; ++side) {
                const uint8_t *const row = (side ? s.goods.data() : bof4_rando_goods()) + shop * kRandoShopSize;
                for (int i = 0; i < row[0]; ++i) lists[side] += (i ? ", " : "") + name(row[3 + 2 * i], row[2 + 2 * i]);
            }
            out += "  " + lists[0] + "\n    now " + lists[1] + "\n";
        }
    }
    psx::write_player_file(in_folder("saves/rando/" + s.hash + "/spoiler.txt"), out);
}
}  // namespace

bool bof4_rando_on() { return session().on; }
const std::string &bof4_rando_seed() { return session().seed; }
int bof4_rando_lesson(int skill) { return bof4_rando_on() && skill >= 0 && skill < 256 ? session().lessons[(size_t)skill] : skill; }
bool bof4_rando_music() { return bof4_rando_on() && session().choice.music; }
int bof4_rando_track(int track) { return bof4_rando_on() && track >= 0 && track < 256 ? session().tracks[(size_t)track] : track; }

std::string bof4_rando_new_seed() {
    const std::string seed = fresh_seed();
    bof4_option_set("randomizer.seed", seed.c_str());
    return seed;
}

/* This runs before main(), when the lists of voices and packs that bof4_option_get() reads first are not to be had yet. So
 * the few rows of the page are read here. */
std::string bof4_ini_row(const char *id) {
    static std::map<std::string, std::string> rows;
    static bool read = false;
    std::string text, line, section;
    if (!read) psx::read_player_file(in_folder("bof4.ini"), text);
    for (std::istringstream in(text); std::getline(in, line);) {
        const auto trim = [](const std::string &t) { const auto a = t.find_first_not_of(" \t\r"); return a == std::string::npos ? std::string() : t.substr(a, t.find_last_not_of(" \t\r") - a + 1); };
        line = trim(line);
        if (!line.empty() && line[0] == '[') section = line.substr(1, line.find(']') - 1);
        else if (const auto eq = line.find('='); eq != std::string::npos) rows[section + "." + trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    read = true;
    const auto it = rows.find(id);
    const Bof4Option *o = bof4_option_find(id);
    return it != rows.end() ? it->second : std::string(o ? o->def : "");
}

void bof4_rando_start() {
    Session &s = session();
    const auto on = [](const char *id) { return bof4_ini_row(id) == "true"; };
    const auto saves_in = [](const std::string &sub) {
        if (save_folder(sub)) return true;
        std::fprintf(stderr, "[rando] settings.toml could not be changed for the saves in \"%s\"\n", sub.c_str());
        return false;
    };
    if (const std::string folder = bof4_ap_start(); !folder.empty()) {      /* the saves of the room; the randomizer rests */
        if (!saves_in(folder)) { bof4_ap_off(); return; }
        std::error_code error;
        std::filesystem::create_directories(in_folder("saves/" + folder), error);
        return;
    }
    if (!on("randomizer.enabled") || bof4_hack_blocks(bof4_option_find("randomizer.enabled"))) { saves_in(""); return; }
    s.seed = bof4_ini_row("randomizer.seed").substr(0, 64);
    if (s.seed.empty()) { s.seed = fresh_seed(); s.fresh = true; }
    s.choice = {on("randomizer.chests"), on("randomizer.hidden"), on("randomizer.shops"), on("randomizer.drops"), on("randomizer.spells"), on("randomizer.masters"),
                on("randomizer.groups"), on("randomizer.music")};
    s.key = bof4_rando_key(s.seed, s.choice);
    s.hash = bof4_rando_hash(s.key);
    s.things = bof4_rando_things(s.key, s.choice);
    s.foes = bof4_rando_drops(s.key, s.choice);
    s.goods = bof4_rando_shops(s.key, s.choice);
    s.lessons = bof4_rando_lessons(s.key, s.choice);
    s.spells = bof4_rando_spells(s.key, s.choice);
    s.tracks = bof4_rando_tracks(s.key, s.choice);
    std::fill(std::begin(s.chest), std::end(s.chest), -1);
    std::fill(std::begin(s.hidden), std::end(s.hidden), -1);
    const auto &places = bof4_rando_places();
    for (size_t i = 0; i < places.size(); ++i) (places[i].hidden ? s.hidden : s.chest)[places[i].number] = (int)i;
    if (!saves_in("rando/" + s.hash)) return;
    std::error_code error;
    std::filesystem::create_directories(in_folder("saves/rando/" + s.hash), error);
    const auto path = in_folder("saves/rando/" + s.hash + "/seed.txt");
    if (std::filesystem::exists(path, error)) {
        Session kept = s;
        if (read_placement(kept, path)) s = kept;
        else std::fprintf(stderr, "[rando] %s is damaged; made again from the seed\n", s.hash.c_str());
    } else write_placement(s, path);
    s.on = true;
    std::fprintf(stderr, "[rando] on, saves in rando/%s\n", s.hash.c_str());
}

void bof4_rando_step() {
    static bool looked = false, done = false;
    if (!looked) { looked = true; check_save_folder(); }
    if (session().fresh) { session().fresh = false; bof4_option_set("randomizer.seed", session().seed.c_str()); }
    if (!bof4_rando_on()) return;
    lessons();
    if (done || psx_mod_read_half(kMode) != kField || name(0, 1).empty()) return;      /* the names are in memory now */
    done = true;
    if (bof4_option_index("randomizer.spoiler") == 1) spoil();
}
