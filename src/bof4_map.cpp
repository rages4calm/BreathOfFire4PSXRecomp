/* The map of the Guide, brought over from the same page of our Breath of Fire III port. It watches where the party walks and
 * remembers what could be seen from there: the game's own ground, walls and models of every cell that was in the picture, the ways
 * out, chests, and hiding places once they were found. Whether a chest is open is read from the game itself.
 *
 * Places here have floors above each other, and the camera turns. The map is drawn from the side one looks from at that
 * moment, as steep as the game does it, so that up on the map is up on the screen. A small arrow points north.
 *
 * Every playthrough has a folder of its own in saves/maps, named by a number in bytes of the save that the game never uses;
 * every part of a place is one small file in it. */
#include "bof4_where.h"
#include "bof4_map.h"
#include "bof4_chests.h"
#include "bof4_options.h"
#include "bof4_rando_gen.h"
#include "bof4_scene.h"
#include "mod_plugins.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <random>
#include <set>
#include <zlib.h>

namespace {

constexpr uint32_t kMode = us(0x80114850), kField = us(0x80114870), kMapNumber = us(0x8011C944), kSection = us(0x8011C946), kMapData = us(0x80116BE8), kLevel = us(0x8011A956);
constexpr uint32_t kParty = us(0x80116FB0), kLeader = us(0x801172AF), kPeople = us(0x801172B0), kFoundBits = us(0x8011B65C), kStory = us(0x8011B7D0);
/* The bits of the hiding places have room for 256, and there are 40. The last bytes of that room say which playthrough this is. */
constexpr uint32_t kGame = us(0x8011B674), kMark = 0x34474D42;
constexpr uint32_t kSpots = us(0x800FAE9C), kLists = us(0x800FB788);                  /* the world map: its places, and lists of what shows them */
constexpr int kWalking = 2, kWorld = 0x805, kChest = 9, kNoNumber = 255, kSide = 256, kStart = 12;

enum Kind : uint8_t { CHEST, SPOT };
struct Door { int16_t x, z, up; int32_t to; };                               /* 64ths of a cell; to: a place, or -1 for a place on the world map */
struct Thing { int16_t x, z, up; uint8_t number, kind; };
struct Place {
    int at = -1, turn = 0x200;
    bool changed = false;
    std::vector<uint8_t> seen = std::vector<uint8_t>((size_t)kSide * kSide, 0);        /* of every cell */
    Bof4Scene scene;                                   /* of the place the party is in all there is, of another one what was seen */
    std::vector<Door> doors;
    std::vector<Thing> things;
    bool world() const { return at >> 8 == kWorld; }
    bool sees(int x, int z) const { return x >= 0 && z >= 0 && x < kSide && z < kSide && seen[(size_t)(z * kSide + x)]; }
};

std::mutex s_lock;
uint32_t s_game = 0;                                   /* the playthrough s_been belongs to */
std::set<int> s_been;
Place s_here, s_other;                                 /* where the party is, and a place somebody looks up */
double s_x = 0, s_z = 0, s_up = 0;                     /* the party, in cells; how high in 64ths */
bool s_stands = false;
double s_view_x = 0, s_view_y = 0, s_view_k = 1, s_aim_x = 0, s_aim_y = 0;       /* the part of the picture shown last; where to look closer */
bool s_aimed = false;
struct Shown { int at = -1, turn = -1; double x = -1, z = -1; bool operator==(const Shown &) const = default; };
Bof4Picture s_picture;                                 /* of the place shown, kept while somebody looks at it */
Shown s_pictured;                                      /* what it is of: the place, and where the party stood */
int s_chosen = -1, s_still = 0, s_since = 0, s_now = -1;

int byte(uint32_t at) { return psx_mod_read_byte(at); }
int half(uint32_t at) { return psx_mod_read_half(at); }
uint32_t pointer(uint32_t at) { const uint32_t p = psx_mod_read_word(at); return p >= 0x80010000 && p < 0x80200000 ? p : 0; }
bool taken(const Thing &t) { return t.kind == CHEST ? bof4_chest_opened(t.number) : byte(kFoundBits + t.number / 8u) >> (t.number & 7) & 1; }
int round_cell(double v) { return (int)std::floor(v / 64 + 0.5); }
bool story(int area, int bit) { return byte(kStory + 4u * (uint32_t)area + (uint32_t)bit / 8) >> (bit % 8) & 1; }
bool on_world(int code, int bit) {                     /* is this place on the world map shown yet, as 800F8844 asks it */
    if (code == 0xFF) return true;
    if (!(code & 0x80)) return story(code, bit);
    for (uint32_t at = pointer(kLists + 4u * (uint32_t)bit), i = 0; at && byte(at) && i < 32; at += 3, ++i)
        if (story(byte(at), byte(at + 1)) != (byte(at + 2) & 1)) return false;
    return true;
}
uint32_t playthrough(bool begin) {
    const uint32_t game = psx_mod_read_word(kGame) == kMark ? psx_mod_read_word(kGame + 4) : 0;
    if (game || !begin) return game;
    const uint32_t made = std::random_device()() | 1;
    psx_mod_write_word(kGame, kMark);
    psx_mod_write_word(kGame + 4, made);
    return made;
}

/* Maps the randomizer has no use for and so no name either (bof4_places.inc), named after the place on the world map they belong to:
 * by the ways that lead to them and by what the people there say. One that could be of two places is left out. */
constexpr struct { int map; const char *name; } kMoreNames[] = {
    {0x200, "Castle"}, {0x201, "Sarai"}, {0x202, "Wyndia"}, {0x206, "Kyria"}, {0x209, "Valley"}, {0x20B, "Synesta"}, {0x20C, "Pabpab"},
    {0x20E, "Wharf"}, {0x20F, "Worent"}, {0x210, "Worent"}, {0x213, "Wyndia"}, {0x215, "Astana"}, {0x216, "Astana"}, {0x217, "Astana"},
    {0x218, "Astana"}, {0x21A, "Wyndia"}, {0x21D, "Pauk"}, {0x21F, "Shikk"}, {0x222, "Shyde"}, {0x223, "Sonne"}, {0x225, "Checkpoint"},
    {0x226, "Ludia"}, {0x227, "Wyndia"}, {0x228, "Hut"}, {0x22B, "Chedo"}, {0x22E, "Synesta"}, {0x22F, "Ludia"}, {0x231, "Kyoin"}, {0x232, "Koshka"},
    {0x236, "Chek"}, {0x402, "Castle"}, {0x403, "Mukto"}, {0x404, "Dam"}, {0x405, "Dam"}, {0x407, "Synesta"}, {0x40C, "North Chamba"},
    {0x40D, "Crash site"}, {0x413, "Woods"}, {0x415, "Woods"}, {0x418, "Tomb"}, {0x419, "Woods"}, {0x41A, "Tomb"}, {0x41D, "Valley"}, {0x425, "Tomb"},
    {0x426, "Tomb"}, {0x42C, "Plains"}, {0x431, "Ahm Fen"}, {0x435, "En Jhou"}, {0x437, "En Jhou"}, {0x439, "Tomb"}, {0x43A, "Astana"},
    {0x43B, "Tomb"}, {0x43E, "Kasq Woods"}, {0x441, "Wychwood"}, {0x448, "River"}, {0x449, "River"}, {0x44A, "North Chamba"}, {0x44B, "North Chamba"},
    {0x44C, "Kyoin"}, {0x452, "Pung'tap"}, {0x455, "Mt. Ryft"}, {0x457, "Mt. Glom"}, {0x45C, "Pung'tap"}, {0x45F, "West Gate"}, {0x466, "Soma"},
    {0x46B, "Sanctum"}, {0x46C, "Sanctum"}, {0x472, "Synesta"}, {0x473, "Hut"}, {0x475, "Tomb"}, {0x477, "Ludia"}, {0x478, "Ludia"},
    {0x485, "Sand Flats"}, {0x487, "Chedo"}, {0x489, "Kasq Woods"}, {0x48C, "Chek"}, {0x48E, "Ludia"}, {0x491, "Saldine"}, {0x494, "Highway"},
    {0x496, "Mt. Glom"}, {0x498, "Castle"}, {0x49D, "Castle"}, {0x49E, "Castle"}, {0x4A4, "Castle"}, {0x4A7, "Castle"}, {0x4AC, "Castle"},
    {0x801, "Plains"}, {0x802, "Plains"}, {0x812, "Camp"}, {0x814, "Oasis"}, {0x81F, "The ship"}, {0x825, "Wychwood"}, {0x828, "Ludia"},
    {0x829, "Fishing spot"}, {0x838, "Koshka"}, {0x83D, "Sinchon"}, {0x844, "Astana"}, {0x845, "Astana"}, {0x846, "Astana"}, {0x84A, "Saldine"},
    {0x1000, "Sarai"}, {0x1001, "Kyria"}, {0x1002, "Synesta"}, {0x1003, "Chamba"}, {0x1005, "Pabpab"}, {0x1006, "Worent"}, {0x1007, "Wharf"},
    {0x1008, "Wyndia"}, {0x1009, "Wyndia"}, {0x100A, "Astana"}, {0x100B, "Wharf"}, {0x100C, "Kyoin"}, {0x100E, "En Jhou"}, {0x100F, "Ludia"},
    {0x1010, "Wharf"}, {0x1011, "Lyp"}, {0x1012, "Pauk"}, {0x1014, "Chek"}, {0x1016, "Ludia"}, {0x1017, "Pung'tap"}, {0x1018, "Pung'tap"},
    {0x1019, "Chiqua"}, {0x101A, "Camp"}, {0x101B, "Shikk"}, {0x101C, "West Gate"}, {0x101D, "Koshka"}, {0x101E, "Sonne"}, {0x1020, "Shyde"},
    {0x1021, "Shyde"}, {0x1022, "West Gate"}, {0x1023, "Wharf"}, {0x1024, "Kwanso"}, {0x1025, "Chedo"}, {0x1026, "Camp"}, {0x1027, "Castle"},
    {0x1028, "Castle"}, {0x1029, "Synesta"}, {0x102A, "Plains"}, {0x102C, "Ludia"}, {0x102D, "Ludia"}, {0x102E, "Camp"}, {0x102F, "Plains"},
    {0x1030, "Chek"}, {0x1034, "Sonne"}, {0x1035, "Saldine"}, {0x1036, "Chek"},
};

/* --- files --------------------------------------------------------------------------------------------------------- */
std::filesystem::path folder_of(uint32_t game) {
    char name[32];
    std::snprintf(name, sizeof name, "saves/maps/%08x", game);
    return std::filesystem::u8path(std::string(bof4_folder()) + name);
}
std::filesystem::path file_of(uint32_t game, int at) {
    char name[32];
    std::snprintf(name, sizeof name, "%04x-%02x.map", at >> 8, at & 255);
    return folder_of(game) / name;
}
constexpr char kKind[] = "B4M1";
void write_place(Place &p) {
    if (!p.changed || p.at < 0 || !s_game) return;
    p.changed = false;
    std::string raw;
    const auto put = [&raw](uint32_t v) { for (int i = 0; i < 4; ++i) raw += (char)(v >> 8 * i & 255); };
    const auto bytes = [&raw](const void *at, size_t n) { raw.append(static_cast<const char *>(at), n); };
    std::vector<Bof4Piece> pieces;                     /* only what was seen, and the pictures on it */
    std::vector<int> number(p.scene.textures.size(), -1);
    std::vector<const Bof4Texture *> textures;
    for (Bof4Piece q : p.scene.pieces) {
        if (!p.sees(q.x, q.z)) continue;
        int &n = number[q.texture];
        if (n < 0) { n = (int)textures.size(); textures.push_back(&p.scene.textures[q.texture]); }
        q.texture = (uint16_t)n;
        pieces.push_back(q);
    }
    put((uint32_t)p.turn); put((uint32_t)p.doors.size()); put((uint32_t)p.things.size()); put((uint32_t)textures.size()); put((uint32_t)pieces.size());
    bytes(p.seen.data(), p.seen.size());
    for (const Door &d : p.doors) { put((uint16_t)d.x | (uint32_t)(uint16_t)d.z << 16); put((uint32_t)(int32_t)d.up); put((uint32_t)d.to); }
    for (const Thing &t : p.things) { put((uint16_t)t.x | (uint32_t)(uint16_t)t.z << 16); put((uint32_t)(int32_t)t.up); put(t.number | (uint32_t)t.kind << 8); }
    for (const Bof4Texture *t : textures) { put(t->w | (uint32_t)t->h << 8); bytes(t->px.data(), t->px.size() * 2); }
    bytes(pieces.data(), pieces.size() * sizeof(Bof4Piece));
    uLongf size = compressBound((uLong)raw.size());
    std::string out = kKind + std::string(4 + size, 0);
    for (int i = 0; i < 4; ++i) out[4 + (size_t)i] = (char)(raw.size() >> 8 * i);
    if (compress2(reinterpret_cast<Bytef *>(&out[8]), &size, reinterpret_cast<const Bytef *>(raw.data()), (uLong)raw.size(), 6) != Z_OK) return;
    out.resize(8 + size);
    std::error_code e;
    const auto path = file_of(s_game, p.at);
    auto next = path; next += ".new";
    std::filesystem::create_directories(path.parent_path(), e);
    { std::ofstream file(next, std::ios::binary); file << out; if (!file.good()) return; }
    std::filesystem::rename(next, path, e);
}
bool read_place(Place &p, int at_place) {
    p = Place();
    std::ifstream file(file_of(s_game, at_place), std::ios::binary);
    const std::string packed((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (packed.size() < 8 || packed.compare(0, 4, kKind)) return false;
    uLongf size = 0;
    for (int i = 0; i < 4; ++i) size |= (uLongf)(uint8_t)packed[4 + (size_t)i] << 8 * i;
    if (size > 64u << 20) return false;
    std::string in(size, 0);
    if (uncompress(reinterpret_cast<Bytef *>(in.data()), &size, reinterpret_cast<const Bytef *>(packed.data()) + 8, (uLong)packed.size() - 8) != Z_OK || size != in.size()) return false;
    size_t at = 0;
    bool whole = true;                                 /* a file cut short is as good as none */
    const auto bytes = [&](void *to, size_t n) { if (at + n > in.size()) { whole = false; std::memset(to, 0, n); } else { std::memcpy(to, in.data() + at, n); at += n; } };
    const auto get = [&]() -> uint32_t { uint8_t b[4]; bytes(b, 4); return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; };
    p.turn = (int)(get() & 4095);
    const uint32_t doors = get(), things = get(), textures = get(), pieces = get();
    bytes(p.seen.data(), p.seen.size());
    if (pieces > in.size() / sizeof(Bof4Piece) || doors > 4096 || things > 4096) { p = Place(); return false; }
    for (uint32_t i = 0; i < doors && whole; ++i) { const uint32_t a = get(), b = get(), c = get(); p.doors.push_back({(int16_t)a, (int16_t)(a >> 16), (int16_t)b, (int32_t)c}); }
    for (uint32_t i = 0; i < things && whole; ++i) { const uint32_t a = get(), b = get(), c = get(); p.things.push_back({(int16_t)a, (int16_t)(a >> 16), (int16_t)b, (uint8_t)c, (uint8_t)(c >> 8)}); }
    for (uint32_t i = 0; i < textures && whole; ++i) {
        const uint32_t a = get();
        Bof4Texture t; t.w = (uint8_t)a; t.h = (uint8_t)(a >> 8); t.px.resize((size_t)t.w * t.h);
        bytes(t.px.data(), t.px.size() * 2);
        whole = whole && t.w && t.h;
        p.scene.textures.push_back(std::move(t));
    }
    p.scene.pieces.resize(pieces);
    bytes(p.scene.pieces.data(), pieces * sizeof(Bof4Piece));
    for (const Bof4Piece &q : p.scene.pieces) whole = whole && q.texture < textures;
    if (!whole || at != in.size()) { p = Place(); return false; }
    p.at = at_place;
    return true;
}
void take_game(uint32_t game) {
    if (game == s_game) return;
    write_place(s_here);
    s_game = game;
    s_here = Place(); s_other = Place(); s_been.clear(); s_chosen = -1; s_picture = Bof4Picture();
    if (!game) return;
    std::error_code e;
    for (const auto &f : std::filesystem::directory_iterator(folder_of(game), e)) {
        unsigned map, part;
        if (f.path().extension() == ".map" && std::sscanf(f.path().stem().string().c_str(), "%4x-%2x", &map, &part) == 2) s_been.insert(bof4_map_place((int)map, (int)part));
    }
}

/* --- looking ------------------------------------------------------------------------------------------------------- */
/* The ways out, the chests and the hiding places of the place the party is in. */
void take_things() {
    Place &p = s_here;
    p.doors.clear(); p.things.clear();
    const auto ground = [&](int x, int z, int floor) { return (int16_t)p.scene.height(x, z, floor); };
    if (p.world()) {
        for (uint32_t i = 0; i < 108; ++i) {
            const uint32_t at = kSpots + 20 * i;
            if ((byte(at) || byte(at + 1)) && on_world(byte(at + 2), byte(at + 3))) p.doors.push_back({(int16_t)(byte(at) * 64), (int16_t)(byte(at + 1) * 64), 0, -1});
        }
        return;
    }
    const uint32_t data = pointer(kMapData), part = (uint32_t)(p.at & 255);
    if (!data) return;
    if (const uint32_t lists = pointer(data); lists)
        if (const uint32_t rows = pointer(lists + 4 * part))
            for (uint32_t i = 0; i < 64 && half(rows + 12 * i) != 0xFFFF; ++i) {
                const uint32_t at = rows + 12 * i;
                const int flags = byte(at + 3), many = std::max(1, byte(at + 10)) - 1, x = byte(at + 4), z = byte(at + 5), floor = flags & 0x80 ? flags >> 4 & 7 : -1;
                const int along_x = flags & 1 ? 0 : many, along_z = flags & 1 ? many : 0;
                const Door d{(int16_t)(x * 64 + along_x * 32), (int16_t)(z * 64 + along_z * 32), ground(x + along_x / 2, z + along_z / 2, floor), bof4_map_place(half(at), byte(at + 2))};
                if (std::none_of(p.doors.begin(), p.doors.end(), [&](const Door &o) { return std::abs(o.x - d.x) + std::abs(o.z - d.z) < 100 && std::abs(o.up - d.up) < 32 && o.to == d.to; })) p.doors.push_back(d);
            }
    for (uint32_t i = 0; i < 32; ++i) {
        const uint32_t at = kPeople + 200 * i;
        if (!byte(at) || byte(at + 1) != kChest || byte(at + 8) == kNoNumber) continue;
        p.things.push_back({(int16_t)((int32_t)psx_mod_read_word(at + 0xC) >> 10), (int16_t)((int32_t)psx_mod_read_word(at + 0x14) >> 10), (int16_t)((int32_t)psx_mod_read_word(at + 0x10) >> 10), (uint8_t)byte(at + 8), CHEST});
    }
    for (const Bof4Chest &c : bof4_chests_of((int)part))    /* a bag is taken away once it is empty */
        if (bof4_chest_opened(c.number) && std::none_of(p.things.begin(), p.things.end(), [&](const Thing &t) { return t.kind == CHEST && t.number == c.number; }))
            p.things.push_back({(int16_t)(c.x * 64), (int16_t)(c.z * 64), ground(c.x, c.z, c.floor), (uint8_t)c.number, CHEST});
    if (const uint32_t lists = pointer(data + 0x14); lists)
        if (const uint32_t rows = pointer(lists + 4 * part))
            for (uint32_t i = 0; i < 64 && byte(rows + 8 * i) != 0xFF; ++i) {
                const uint32_t at = rows + 8 * i;
                if (byte(at + 7) >= 0x20) continue;      /* a text or a script */
                p.things.push_back({(int16_t)(byte(at) * 64), (int16_t)(byte(at + 1) * 64), ground(byte(at), byte(at + 1), -1), (uint8_t)byte(at + 6), SPOT});
            }
}
/* The place as it is now. It may have changed since the party came in: a bridge is gone, a chest came. */
void take_place() {
    s_here.scene = Bof4Scene();
    bof4_scene_take(s_here.scene);
    take_things();
}
#if !defined(PSX_NO_DEBUG_TOOLS)
bool everything() { static const bool all = std::getenv("BOF4_MAP_ALL") != nullptr; return all; }       /* tests only, never in a release */
#else
constexpr bool everything() { return false; }
#endif

void enter(int at) {
    const auto from = std::chrono::steady_clock::now();
    const auto passed = [from] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count(); };
    double wrote = 0;
    if (s_here.at != at) {
        write_place(s_here);
        wrote = passed();
        read_place(s_here, at);
        s_here.at = at;
    }
    take_place();
    if (!s_been.count(at)) { s_been.insert(at); s_here.changed = true; }
    if (everything()) std::fprintf(stderr, "[map] enters %04x-%02x: %.1f ms, %.1f of them for the file of the last place\n", at >> 8, at & 255, passed(), wrote);
}

/* Everything that is in the picture now, on every screen shape alike. */
void look() {
    const Bof4Look camera = bof4_scene_look();
    if (!camera.good) return;
    Place &p = s_here;
    p.turn = p.world() ? 0 : bof4_scene_turn(camera);
    for (const Bof4Piece &q : p.scene.pieces) {
        uint8_t &seen = p.seen[(size_t)(q.z * kSide + q.x)];
        if (seen || (!everything() && !bof4_scene_sees(camera, q))) continue;
        seen = 1;
        p.changed = true;
    }
}

const Place &shown() { return s_chosen >= 0 && s_chosen != s_here.at ? s_other : s_here; }
/* Not in the first moments of the next place: s_here is still the one before. */
bool present() { return s_here.at >= 0 && s_stands && bof4_map_place(half(kMapNumber), byte(kSection)) == s_here.at; }

/* A camp, the camp's tent, the title and the like: nothing to explore. */
bool no_map(int map) { return map == 0x21D || map == 0x21E; }

std::string name_of(int map) {
    if (map == kWorld) return "World map";
    std::string s = bof4_rando_map(map);
    if (s != "somewhere") return s.substr(0, s.find(" and "));       /* "Kyria and its cave": here every map stands for itself */
    for (const auto &more : kMoreNames) if (more.map == map) return more.name;
    return map >= 0x800 && map < 0x850 ? "On the road" : "A place without a name";       /* what one comes upon between two places of the world map */
}
std::vector<int> parts_of(int at) {
    std::vector<int> all;
    const std::string name = name_of(at >> 8);
    for (const int o : s_been) if (name_of(o >> 8) == name) all.push_back(o);
    return all;
}

} // namespace

bool bof4_map_on() { return bof4_option_index("game.guide") > 0; }

void bof4_map_step() {
    static unsigned seen = ~0u;
    static bool on = false;
    if (seen != bof4_options_generation) { seen = bof4_options_generation; on = bof4_map_on(); }
    const int level = byte(kLevel), map = half(kMapNumber), at = bof4_map_place(map, byte(kSection));
    if (!on || half(kMode) != kWalking || byte(kField) == 4 || level <= 0 || level >= 100 || no_map(map)) { s_still = 0; return; }
    if (at != s_now) { s_now = at; s_still = 0; }
    const uint32_t who = kParty + 0xFCu * (uint32_t)byte(kLeader);
    const double x = (int32_t)psx_mod_read_word(who + 0xC) / 65536.0, z = (int32_t)psx_mod_read_word(who + 0x14) / 65536.0;
    if (byte(kLeader) > 2 || !(byte(who) & 2) || (x == 0 && z == 0)) { s_still = 0; return; }        /* a scene without the party */
    if (++s_still < kStart) return;                    /* the map is there and lit */
    std::lock_guard<std::mutex> lock(s_lock);
    const uint32_t game = playthrough(true);
    if (game != s_game) take_game(game);
    if (s_here.at != at || s_still == kStart) enter(at);
    if (++s_since > 3600) { s_since = 0; write_place(s_here); }
    const bool moved = x != s_x || z != s_z;
    s_x = x; s_z = z; s_up = (int32_t)psx_mod_read_word(who + 0x10) / 1024.0; s_stands = true;
    if (moved ? s_still % 6 == 0 : s_still % 30 == 0) look();
}
void bof4_map_close() { std::lock_guard<std::mutex> lock(s_lock); write_place(s_here); }

void bof4_map_choose(int place) {
    std::lock_guard<std::mutex> lock(s_lock);
    s_chosen = place;
    s_picture = Bof4Picture();
    if (place >= 0 && place != s_here.at) read_place(s_other, place);
}
int bof4_map_chosen() { return s_chosen; }
void bof4_map_other(int by) {
    int next = -1;
    {
        std::lock_guard<std::mutex> lock(s_lock);
        const int at = s_chosen >= 0 ? s_chosen : s_here.at;
        const auto all = parts_of(at);
        const auto here = std::find(all.begin(), all.end(), at);
        if (all.size() < 2 || here == all.end()) return;
        next = all[(size_t)((here - all.begin()) + by + (int)all.size()) % all.size()];
    }
    bof4_map_choose(next);
}

std::vector<std::pair<std::string, int>> bof4_map_places() {
    std::lock_guard<std::mutex> lock(s_lock);
    std::vector<std::pair<std::string, int>> all;
    if (!s_game || playthrough(false) != s_game) return all;
    for (const int at : s_been) {
        const std::string name = name_of(at >> 8);
        if (std::none_of(all.begin(), all.end(), [&](const auto &o) { return o.first == name; })) all.push_back({name, at});
    }
    std::sort(all.begin(), all.end());
    return all;
}
int bof4_map_first(int place) {
    std::lock_guard<std::mutex> lock(s_lock);
    const auto all = parts_of(place);
    return all.empty() ? place : all.front();
}

Bof4MapText bof4_map_text() {
    std::lock_guard<std::mutex> lock(s_lock);
    Bof4MapText t;
    if (!s_game || playthrough(false) != s_game) return t;
    const Place &p = shown();
    if (s_chosen < 0 && !present()) { t.soon = !no_map(half(kMapNumber)); return t; }
    if (p.at < 0) return t;
    const auto all = parts_of(p.at);
    t.name = name_of(p.at >> 8); t.world = p.world(); t.here = &p == &s_here && present(); t.empty = false;
    t.parts = (int)all.size(); t.part = (int)(std::find(all.begin(), all.end(), p.at) - all.begin()) + 1;
    for (const Thing &g : p.things) { Bof4Found &f = g.kind == CHEST ? t.chests : t.spots; ++f.all; f.had += taken(g); }
    return t;
}

void bof4_map_aim(int x, int y) {
    std::lock_guard<std::mutex> lock(s_lock);
    s_aim_x = s_view_x + x / s_view_k; s_aim_y = s_view_y + y / s_view_k;
    s_aimed = true;
}

void bof4_map_draw(std::vector<uint32_t> &px, int w, int h, int size, bool close, int *pan_x, int *pan_y) {
    px.assign((size_t)w * (size_t)h, 0xFF000000);
    std::lock_guard<std::mutex> lock(s_lock);
    const Place &p = shown();
    const bool here = &p == &s_here && present();
    if (p.at < 0 || (s_chosen < 0 && !here)) return;
    if (const Shown now{p.at, p.turn, here ? s_x : -1, here ? s_z : -1}; s_picture.px.empty() || s_pictured != now) {
        const auto from = std::chrono::steady_clock::now();
        if (here && s_still >= kStart) take_place();
        Bof4Scene part;                                /* what was seen of it */
        const Bof4Scene *what = &p.scene;
        if (&p == &s_here) {
            part.textures = p.scene.textures;
            for (const Bof4Piece &q : p.scene.pieces) if (p.sees(q.x, q.z)) part.pieces.push_back(q);
            what = &part;
        }
        s_picture = bof4_scene_draw(*what, p.turn, p.world());
        s_pictured = now;
        if (everything()) std::fprintf(stderr, "[map] %04x-%02x: %zu of %zu pieces, %zu pictures, %d by %d, turn %03x, %.1f ms\n", p.at >> 8, p.at & 255, what->pieces.size(), p.scene.pieces.size(), p.scene.textures.size(), s_picture.w,
                                       s_picture.h, (unsigned)p.turn, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count());
    }
    const Bof4Picture &all = s_picture;
    if (all.px.empty()) return;
    /* The whole place, or so close that a dot of the game is a few dots of the screen. */
    const double fit = std::min((double)w / all.w, (double)h / all.h), k = close ? std::max(1.0, std::ceil(fit)) * std::max(1, size / 2) : std::min(fit, (double)std::max(2, size));
    int sx, sy;
    double mid_x = all.w / 2.0, mid_y = all.h / 2.0, party_x = mid_x, party_y = mid_y;
    if (here) { all.place(s_x, s_z, s_up, &sx, &sy); party_x = sx; party_y = sy; }
    if (close && s_aimed) {                            /* round the point that was clicked */
        *pan_x = (int)std::lround((s_aim_x - party_x) * k); *pan_y = (int)std::lround((s_aim_y - party_y) * k);
        s_aimed = false;
    }
    if (close) { mid_x = party_x; mid_y = party_y; }
    const auto keep = [](double at, double all, double part) { return all <= part ? all / 2 : std::clamp(at, part / 2, all - part / 2); };
    const double at_x = close ? keep(mid_x + *pan_x / k, all.w, w / k) : mid_x, at_y = close ? keep(mid_y + *pan_y / k, all.h, h / k) : mid_y;
    *pan_x = close ? (int)std::lround((at_x - mid_x) * k) : 0; *pan_y = close ? (int)std::lround((at_y - mid_y) * k) : 0;
    const double x0 = at_x - w / k / 2, y0 = at_y - h / k / 2;
    s_view_x = x0; s_view_y = y0; s_view_k = k;
    const int steps = std::clamp((int)std::ceil(1 / k), 1, 6);                          /* made smaller, a dot is the middle of several */
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            unsigned r = 0, g = 0, b = 0, n = 0;
            for (int v = 0; v < steps; ++v)
                for (int u = 0; u < steps; ++u) {
                    const int x = (int)std::floor(x0 + (i + (u + 0.5) / steps) / k), y = (int)std::floor(y0 + (j + (v + 0.5) / steps) / k);
                    if (x < 0 || y < 0 || x >= all.w || y >= all.h) continue;
                    const uint32_t c = all.px[(size_t)y * (size_t)all.w + (size_t)x];
                    if (!(c >> 24)) continue;
                    r += c & 255; g += c >> 8 & 255; b += c >> 16 & 255; ++n;
                }
            const unsigned full = (unsigned)(steps * steps);
            if (n) px[(size_t)j * (size_t)w + (size_t)i] = 0xFF000000u | b / full << 16 | g / full << 8 | r / full;
        }
    /* The marks, in dots of the menu's letters. */
    const auto box = [&](int x, int y, int bw, int bh, uint32_t c) {
        for (int j = std::max(0, y); j < std::min(h, y + bh); ++j) for (int i = std::max(0, x); i < std::min(w, x + bw); ++i) px[(size_t)j * (size_t)w + (size_t)i] = c;
    };
    const auto rgb = [](unsigned r, unsigned g, unsigned b) { return 0xFF000000u | b << 16 | g << 8 | r; };
    const auto mark = [&](int cx, int cy, const char *const *rows, int across, int down) {
        for (int j = 0; j < down; ++j)
            for (int i = 0; i < across; ++i) {
                const char c = rows[j][i];
                if (c == ' ') continue;
                const uint32_t to = c == '#' ? rgb(14, 10, 14) : c == 'g' ? rgb(255, 204, 72) : c == 'b' ? rgb(158, 96, 28) : c == 'w' ? rgb(255, 255, 255) : c == 's' ? rgb(150, 142, 130) : c == 'r' ? rgb(226, 58, 58) : c == 'o' ? rgb(255, 150, 60) : rgb(96, 180, 246);
                box(cx + (2 * i - across) * size / 2, cy + (2 * j - down) * size / 2, size, size, to);
            }
    };
    const auto spot = [&](double x, double z, double up) {
        all.place(x, z, up, &sx, &sy);
        sx = (int)std::lround((sx - x0) * k); sy = (int)std::lround((sy - y0) * k);
    };
    static const char *const kNew[] = {"   #   ", "  #o#  ", " #ooo# ", "#ooooo#", " #ooo# ", "  #o#  ", "   #   "},
                      *const kKnown[] = {"   #   ", "  #k#  ", " #kkk# ", "#kkkkk#", " #kkk# ", "  #k#  ", "   #   "};
    static const char *const kShut[] = {"#########", "#ggggggg#", "#gggwggg#", "#bbbwbbb#", "#ggggggg#", "#ggggggg#", "#########"};
    static const char *const kOpen[] = {"#########", "#s#####s#", "#s#####s#", "#sssssss#", "#s#####s#", "#sssssss#", "#########"};
    static const char *const kFound[] = {"###", "#s#", "###"}, *const kSpot[] = {" ### ", "#www#", "#www#", "#www#", " ### "};
    static const char *const kParty[] = {"  ###  ", " #www# ", "#wrrrw#", "#wrrrw#", "#wrrrw#", " #www# ", "  ###  "};
    const auto near = [&](int x, int z, int far = 2) { for (int j = -far; j <= far; ++j) for (int i = -far; i <= far; ++i) if (p.sees(x + i, z + j)) return true; return false; };       /* a way out may lie just past the last cell */
    for (const Door &d : p.doors)
        if (near(round_cell(d.x), round_cell(d.z))) { spot(d.x / 64.0, d.z / 64.0, d.up); if (d.to < 0) mark(sx, sy, kSpot, 5, 5); else mark(sx, sy, s_been.count(d.to) ? kKnown : kNew, 7, 7); }
    for (const Thing &t : p.things) {
        const bool had = taken(t);
        if (!near(round_cell(t.x), round_cell(t.z), had ? 2 : 1) || (t.kind == SPOT && !had)) continue;      /* what the game itself keeps out of sight is shown once it was found */
        spot(t.x / 64.0, t.z / 64.0, t.up);
        if (t.kind == CHEST) mark(sx, sy, had ? kOpen : kShut, 9, 7); else mark(sx, sy, kFound, 3, 3);
    }
    if (here) { spot(s_x, s_z, s_up); mark(sx, sy, kParty, 7, 7); }
    /* North: the way that is away from who looks when nothing was turned. */
    const double nx = -all.front, ny = -all.side;
    const int cx = w - 13 * size, cy = 13 * size;
    for (int j = -9 * size; j <= 9 * size; ++j)
        for (int i = -9 * size; i <= 9 * size; ++i) {
            const double along = (i * nx + j * ny) / size, across = std::abs(i * ny - j * nx) / size;
            const double thick = (8 - std::abs(along)) * 0.3;     /* a needle, like the game's own */
            const bool edge = across < thick + 1.2 && std::abs(along) < 9, in = across < thick;
            if (edge) box(cx + i, cy + j, 1, 1, in ? along > 0 ? rgb(226, 58, 58) : rgb(255, 255, 255) : rgb(14, 10, 14));
        }
}

#if !defined(PSX_NO_DEBUG_TOOLS)
/* For tests: "bof4.map" answers with the place it is in, where the party stands and how long it has been there. */
static int command(const char *, char *out, int cap) {
    std::lock_guard<std::mutex> lock(s_lock);
    int seen = 0;
    for (const uint8_t c : s_here.seen) seen += c;
    std::snprintf(out, (size_t)cap, "%04x-%02x at %.1f %.1f %.0f still %d present %d seen %d pieces %zu doors %zu things %zu been %zu game %08x", s_here.at >> 8, s_here.at & 255, s_x, s_z, s_up, s_still, present(), seen,
                  s_here.scene.pieces.size(), s_here.doors.size(), s_here.things.size(), s_been.size(), s_game);
    return 0;
}
[[maybe_unused]] static const int s_command = psx_mod_register_command("bof4.map", command);
#endif
