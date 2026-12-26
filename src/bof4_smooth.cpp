/* Smooth motion: the game draws 30 pictures a second, the toolkit draws those in between ([video] smooth_motion). For
 * that it has to know what is the same thing in two pictures, and here everything gets its name.
 *
 * A tile of the map is named by its place in memory, so the tiles are drawn one by one. A model leaves out the faces that
 * cannot be seen: each face is recognised by its texture and by being nearest to where it should have moved. A character is
 * a few squares, other ones at each picture of its walk: it moves as a whole. Letters, windows and menus stay unnamed, as
 * the newer picture has them. Addresses of functions are from the documentation of bof4-recomp and from the game's code. */
#include <algorithm>
#include <cstdlib>
#include <unordered_map>

#include "bof4_options.h"
#include "bof4_smooth.h"
#include "bof4_walls.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"
#include "pgxp.h"

namespace {

constexpr uint32_t kScratch = 0x1F800000;
constexpr uint32_t kMapPacket = kScratch + 0x6C;       /* the next free packet for tiles and models */
constexpr uint32_t kRuns = kScratch + 0x90, kList = 0x8017C618;        /* the rows of tiles: how many, and the list */
constexpr uint32_t kFloors = 0x80143958, kWalls = 0x80144800;          /* draw the listed tiles: first the ground, then what stands up */
constexpr uint32_t kModel = 0x80145D90, kPlaced = kScratch + 0x108;    /* draws one model of the map, this one */
constexpr uint32_t kThings = 0x80145958, kThing = 0x80146FA0;          /* doors, chests and the like: draws them all; begins with one */
constexpr uint32_t kSprite = 0x8014193C, kPacket = 0x80116CC0;         /* draws one person; the next free packet for these */
constexpr uint32_t kShadows = 0x80118BB0, kShadowsEnd = kShadows + 35 * 52;
constexpr uint32_t kDrawList = 0x8016C034;             /* DrawOTagEnv: sends the picture */
constexpr uint32_t kTail = 0x8017C388;                 /* the library ends every picture with a copy of two dots onto themselves */
constexpr uint32_t kMode = 0x80114850, kMap = 0x8011C944;
constexpr uint32_t kFace = 52;                         /* a square of a map or model: POLY_GT4 */
enum : uint64_t { FLOOR = 1ull << 60, FACE = 2ull << 60, WALL = 0 };

uint32_t s_picture = 2;

int half(uint32_t at) { return (int16_t)psx_mod_read_half(at); }

/* --- models ---------------------------------------------------------------------------------------------------------- */
struct Face { uint32_t at; uint64_t texture; int x, y; uint64_t name; };
struct Group { uint32_t picture = 0; std::vector<Face> faces; };
std::unordered_map<uint64_t, Group> s_groups;
uint64_t s_names;

/* Names the faces that this model has just written. */
void faces(uint64_t who, uint32_t first, uint32_t end) {
    if (end <= first || (end - first) % kFace || end - first > 1024 * kFace) return;
    Group &old = s_groups[who];
    std::vector<Face> now;
    now.reserve((end - first) / kFace);
    for (uint32_t at = first; at < end; at += kFace) {
        Face f{at, 1469598103934665603ull, 0, 0, 0};
        for (int i = 0; i < 4; i++) {
            const uint32_t corner = at + 8 + 12 * (uint32_t)i;
            f.texture = (f.texture ^ psx_mod_read_word(corner + 4)) * 1099511628211ull;
            f.x += half(corner);
            f.y += half(corner + 2);
        }
        now.push_back(f);
    }
    std::vector<Face> was;
    if (s_picture - old.picture == 1) was.swap(old.faces);
    /* how far it moved: the middle one of those that can only be one face */
    std::unordered_map<uint64_t, std::pair<int, const Face *>> one;
    for (const Face &f : was) one[f.texture] = {one[f.texture].first + 1, &f};
    std::unordered_map<uint64_t, int> many;
    for (const Face &f : now) many[f.texture]++;
    std::vector<int> dx, dy;
    for (const Face &f : now)
        if (const auto it = one.find(f.texture); it != one.end() && it->second.first == 1 && many[f.texture] == 1) {
            dx.push_back(f.x - it->second.second->x);
            dy.push_back(f.y - it->second.second->y);
        }
    const auto middle = [](std::vector<int> &v) {
        if (v.empty()) return 0;
        std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
        return v[v.size() / 2];
    };
    const int mx = middle(dx), my = middle(dy);
    for (Face &f : now) {
        Face *best = nullptr;
        int near = 4 * 24;                             /* the sums are of four corners */
        for (Face &o : was)
            if (o.name && o.texture == f.texture)
                if (const int d = std::abs(f.x - o.x - mx) + std::abs(f.y - o.y - my); d < near) near = d, best = &o;
        f.name = best ? best->name : ++s_names;
        if (best) best->name = 0;                      /* taken */
        psx_mod_draw_owner_range(f.at, f.at + kFace, FACE | f.name, 0);
    }
    old.picture = s_picture;
    old.faces.swap(now);
}

int model(CPUState *cpu) {
    if (!psx_mod_draw_interpolation_active()) return 0;
    const uint32_t who = psx_mod_read_word(kPlaced), first = psx_mod_read_word(kMapPacket);
    func_override_call_original(cpu);
    faces(who, first, psx_mod_read_word(kMapPacket));
    return 1;
}

uint32_t s_thing, s_thing_first;
bool s_things;

int thing(CPUState *cpu) {
    if (!s_things) return 0;
    const uint32_t at = psx_mod_read_word(kMapPacket);
    if (s_thing) faces(s_thing, s_thing_first, at);
    s_thing = cpu->gpr[4];
    s_thing_first = at;
    return 0;
}

int things(CPUState *cpu) {
    if (!psx_mod_draw_interpolation_active()) return 0;
    s_things = true;
    s_thing = 0;
    func_override_call_original(cpu);
    if (s_thing) faces(s_thing, s_thing_first, psx_mod_read_word(kMapPacket));
    s_things = false;
    return 1;
}

/* --- people ---------------------------------------------------------------------------------------------------------- */
struct Place { uint32_t picture; int x, y, dx, dy; bool known; };
std::unordered_map<uint32_t, Place> s_places;
uint32_t s_last;                                       /* whose shadow comes next */

/* "Steady 3D" draws the ground in its exact place, parts of a dot included, but the game works out a person's corners in whole
 * dots, so everyone would tremble on it. The console's own projection knows the exact place (+4 of the record); the corners
 * are that place plus the pieces of the picture: x, y, two places in the texture, width, height and one byte more, times the size. */
PGXPNativeWord exact_place(uint32_t record) {
    PGXPNativeWord place{};
    const uint32_t at = record + 4, word = psx_mod_read_word(at);
    if (!pgxp_active() || !pgxp_native_capture_words(&at, &word, &place, 1)) return {};
    if ((place.word.flags & (PGXP_F_VXY | PGXP_F_UNCLAMPED)) != PGXP_F_VXY) return {};
    return place;
}
void exact_corners(const PGXPNativeWord &place, uint32_t record, uint32_t first, uint32_t end) {
    uint32_t piece = psx_mod_read_word(record + 0x20) + (uint16_t)half(record + 0x2E);
    const int pieces = psx_mod_read_byte(piece++), flip = psx_mod_read_byte(record + 0xD);
    const bool sized = psx_mod_read_byte(record + 0xF) != 0;
    const int64_t wide = sized ? (int32_t)psx_mod_read_word(record + 0x10) : 65536, tall = sized ? (int32_t)psx_mod_read_word(record + 0x14) : 65536;
    for (int i = 0; i < pieces && first + 40 <= end; i++, piece += 7, first += 40) {
        const int x = (int8_t)psx_mod_read_byte(piece), y = (int8_t)psx_mod_read_byte(piece + 1);
        const int xs[] = {x, x + psx_mod_read_byte(piece + 4)}, ys[] = {y, y + psx_mod_read_byte(piece + 5)};
        for (uint32_t k = 0; k < 4; k++) {
            const uint32_t at = first + 8 + 8 * k;
            PGXPNativeWord corner = place;
            corner.source = 0;
            corner.word.value = psx_mod_read_word(at);
            corner.word.z = 0;
            corner.word.projection = {};
            corner.word.flags = PGXP_F_VXY | PGXP_F_DX | PGXP_F_DY;      /* D: the game rounded it once more, that is no other place */
            corner.word.x16 += (int32_t)((flip & 1 ? -1 : 1) * xs[k & 1] * wide);
            corner.word.y16 += (int32_t)((flip & 2 ? -1 : 1) * ys[k >> 1] * tall);
            pgxp_native_publish_words(&at, &corner, 1);
        }
        /* An exact picture counts as part of the 3D world, which gets the console's dot pattern. Where no colour is laid over it,
         * it can say that it wants its own colours as they are: the same picture, without dots. */
        if ((psx_mod_read_word(first + 4) & 0xFFFFFF) == 0x808080) psx_mod_write_byte(first + 7, psx_mod_read_byte(first + 7) | 1);
    }
}

int sprite(CPUState *cpu) {
    if (!psx_mod_draw_interpolation_active() && !bof4_walls_wanted() && !pgxp_active()) return 0;
    static PGXPNativeWord s_exact;
    const uint32_t record = cpu->gpr[4], first = psx_mod_read_word(kPacket);
    const bool shadow = record >= kShadows && record < kShadowsEnd;
    const uint32_t who = shadow ? s_last | 1 : record;
    if (!shadow) s_last = record, s_exact = exact_place(record);        /* a shadow lies at its owner's place */
    else if (s_exact.word.value != psx_mod_read_word(record + 4)) s_exact = {};
    const bool exact = s_exact.word.valid;
    const int32_t x = exact ? s_exact.word.x16 : half(record + 4) * 65536, y = exact ? s_exact.word.y16 : half(record + 6) * 65536;
    func_override_call_original(cpu);
    const uint32_t end = psx_mod_read_word(kPacket);
    if (exact) exact_corners(s_exact, record, first, end);
    Place &p = s_places[who];
    if (p.picture != s_picture) {
        p.known = s_picture - p.picture == 1;
        p.dx = p.known ? x - p.x : 0;
        p.dy = p.known ? y - p.y : 0;
        p.x = x;
        p.y = y;
        p.picture = s_picture;
    }
    if (end > first && end - first < 0x4000 && psx_mod_draw_interpolation_active()) psx_mod_draw_owner_moved(first, end, p.dx, p.dy);
    bof4_walls_person(record, first, end);
    return 1;
}

/* --- the picture ------------------------------------------------------------------------------------------------------ */
enum { FIELD = 2, BATTLE = 5 };

/* The two dots are in the corner of the picture on screen, so that copy looks like a change to it, though it changes
 * nothing. While pictures are drawn in between, the command is left empty. */
void tail(bool empty) {
    static const uint32_t copy[] = {0x80000000, 0, 0, 0x00010002};
    for (uint32_t i = 0; i < 4; i++)
        if (psx_mod_read_word(kTail + 4 * i) != (empty ? copy[i] : 0)) return;
    for (uint32_t i = 0; i < 4; i++) psx_mod_write_word(kTail + 4 * i, empty ? 0 : copy[i]);
}

int send(CPUState *cpu) {
    bof4_walls_send(cpu, cpu->gpr[4]);
    bof4_picture_send();
    psx_mod_draw_owner_range(0, 0, 0, 0);              /* names nothing: it only says that this game gives names */
    tail(psx_mod_draw_interpolation_active());
    if (!psx_mod_draw_interpolation_active()) return 0;
    static uint32_t place = 0;
    const uint32_t now = (uint32_t)psx_mod_read_half(kMode) << 16 | psx_mod_read_half(kMap);
    if (now != place) {
        psx_mod_draw_interpolation_cut();              /* another map, or a battle begins */
        s_groups.clear();
        s_places.clear();
    }
    place = now;
    ++s_picture;
    return 0;
}

struct Register {
    Register() {
        func_override_add("bof4.smooth.model", kModel, model, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.things", kThings, things, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.thing", kThing, thing, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.sprite", kSprite, sprite, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.send", kDrawList, send, FO_CREDIT_SELF);
    }
} s_register;

}  // namespace

void bof4_smooth_tiles(CPUState *cpu, const std::vector<Bof4Run> &runs) {
    const uint32_t kept[] = {psx_mod_read_word(kList), psx_mod_read_word(kList + 4)};
    const uint16_t many = psx_mod_read_half(kRuns);
    for (const auto &[draw, kind] : {std::pair<uint32_t, uint64_t>{kFloors, FLOOR}, {kWalls, WALL}})
        for (const Bof4Run &run : runs)
            for (uint32_t i = 0; i < (run.where & 0xFFFF); i++) {
                const uint32_t tile = run.tiles + 16 * i, first = psx_mod_read_word(kMapPacket);
                /* bit 0: it has ground; without, the rest of the number is how many walls it has */
                if (const uint32_t what = psx_mod_read_half(tile); kind == FLOOR ? !(what & 1) : !what) continue;
                const uint32_t where = (run.where & 0xFF000000) | ((run.where >> 16) + i & 0xFF) << 16;
                const uint64_t name = (uint64_t)where << 16 | tile;    /* the same tile may lie in several places */
                psx_mod_write_word(kList, tile);
                psx_mod_write_word(kList + 4, where | 1);
                psx_mod_write_half(kRuns, 1);
                psx_mod_call_guest(cpu, draw, cpu->gpr[31], 0, 0, 0, 0);
                const uint32_t end = psx_mod_read_word(kMapPacket);
                if (kind == WALL) faces(name, first, end);             /* some of its walls may be out of sight */
                else if (end > first && end - first <= 64 * kFace) psx_mod_draw_owner_range(first, end, FLOOR | name, 0);
            }
    psx_mod_write_word(kList, kept[0]);
    psx_mod_write_word(kList + 4, kept[1]);
    psx_mod_write_half(kRuns, many);
}
