/* Smooth motion: the game draws 30 pictures a second, the toolkit draws those in between ([video] smooth_motion). For
 * that it has to know what is the same thing in two pictures, and here everything gets its name.
 *
 * Every square of the ground, of a wall and of a model passes one small function of the game on its way to the screen, the
 * place for effects such as waves. There the game's own number of that square is at hand, and that is its name. A door or a
 * chest does not pass there: which square is which is worked out from the model and its place in the world. Never guess it
 * from how things look: neighbours have the same picture, and a wrong partner bends the walls. A character is a few squares,
 * other ones at each picture of its walk: it moves as a whole. Letters, windows and menus stay unnamed, as the newer picture
 * has them. Addresses of functions are from the documentation of bof4-recomp and from the game's code. */
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <unordered_map>
#include <vector>

#include "bof4_options.h"
#include "bof4_walls.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"
#include "pgxp.h"

namespace {

constexpr uint32_t kScratch = 0x1F800000;
constexpr uint32_t kMapPacket = kScratch + 0x6C;       /* the next free packet for tiles and models */
constexpr uint32_t kFloors = 0x80143958, kWalls = 0x80144800;          /* draw the listed tiles: first the ground, then what stands up */
constexpr uint32_t kSquare = 0x8014BC44, kEffect = kScratch + 0xA8;    /* every square passes here if a map effect is on; its number, 0 for none */
constexpr uint32_t kTile = kScratch + 0xF8, kWall = kScratch + 0xFC, kModelFace = kScratch + 0x104, kTilePlace = kScratch + 0x40;
constexpr uint32_t kModel = 0x80145D90, kPlaced = kScratch + 0x108;    /* draws one model of the map, this one */
constexpr uint32_t kThings = 0x80145958, kThing = 0x80146FA0;          /* doors, chests and the like: draws them all; begins with one */
constexpr uint32_t kSprite = 0x8014193C, kPacket = 0x80116CC0;         /* draws one person; the next free packet for these */
constexpr uint32_t kShadows = 0x80118BB0, kShadowsEnd = kShadows + 35 * 52;
constexpr uint32_t kDrawList = 0x8016C034;             /* DrawOTagEnv: sends the picture */
constexpr uint32_t kTail = 0x8017C388;                 /* the library ends every picture with a copy of two dots onto themselves */
constexpr uint32_t kMode = 0x80114850, kMap = 0x8011C944;
constexpr uint32_t kFace = 52;                         /* a square of a map or model: POLY_GT4 */
enum : uint64_t { SQUARE = 1ull << 60, GUESSED = 2ull << 60, PART = 3ull << 60 };

uint32_t s_picture = 2;

int half(uint32_t at) { return (int16_t)psx_mod_read_half(at); }

/* --- the map: ground, walls and models ------------------------------------------------------------------------------------ */
uint32_t s_drawer, s_first;                            /* which of the three is at work; where the square before begins */
uint64_t s_square;                                     /* and its name */

uint64_t mix(uint64_t h, uint32_t v) { return (h ^ v) * 0x9E3779B97F4A7C15ull ^ h >> 29; }

void square_done() {
    const uint32_t end = psx_mod_read_word(kMapPacket);
    if (s_square && end > s_first && end - s_first <= 8 * kFace) psx_mod_draw_owner_range(s_first, end, s_square, 0);
    s_first = end;
    s_square = 0;
}

int square(CPUState *) {
    if (!s_drawer) return 0;
    square_done();
    uint64_t name = mix(0x60, s_drawer);
    if (s_drawer == kModel) name = mix(mix(name, psx_mod_read_word(kPlaced)), psx_mod_read_word(kModelFace));
    else {
        name = mix(mix(mix(name, psx_mod_read_word(kTile)), psx_mod_read_half(kTilePlace)), psx_mod_read_half(kTilePlace + 4));
        if (s_drawer == kWalls) name = mix(name, psx_mod_read_word(kWall));
    }
    s_square = SQUARE | name >> 4;
    return 0;                                          /* the game's own effects go on; number 0 does nothing */
}

template <uint32_t drawer> int map_part(CPUState *cpu) {
    if (!psx_mod_draw_interpolation_active() || s_drawer) return 0;
    const uint8_t effect = psx_mod_read_byte(kEffect);
    if (!effect) psx_mod_write_byte(kEffect, 1);
    s_drawer = drawer;
    s_first = psx_mod_read_word(kMapPacket);
    s_square = 0;
    func_override_call_original(cpu);
    square_done();
    s_drawer = 0;
    psx_mod_write_byte(kEffect, effect);
    return 1;
}

/* --- doors, chests, cranes, fans ------------------------------------------------------------------------------------------ */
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
        psx_mod_draw_owner_range(f.at, f.at + kFace, GUESSED | f.name, 0);
    }
    old.picture = s_picture;
    old.faces.swap(now);
}

/* A thing with parts that move is a model of its own (0x1F8000A0): parts of 16 bytes, each with a matrix (0x1F8000DC, 56 bytes), corners of 4 bytes
 * and squares of 20. The game leaves out the squares that cannot be seen and keeps no number, so the corners are put on the
 * screen once more, and each square drawn is the one of the model that lies exactly there. */
constexpr uint32_t kThingModel = kScratch + 0xA0, kThingMatrix = kScratch + 0xDC;

float s_screen[3];                                     /* its middle, and how far away it stands */
unsigned s_guessed, s_exact_things;

bool exact_squares(uint32_t who, uint32_t first, uint32_t end) {
    const uint32_t model = psx_mod_read_word(kThingModel);
    if (model < 0x80010000 || model >= 0x80200000 || (end - first) % kFace) return false;
    const uint32_t parts = psx_mod_read_half(model + 4), matrices = psx_mod_read_word(kThingMatrix) - 0x38 * parts;
    if (!parts || parts > 64 || matrices < 0x80010000 || matrices >= 0x80200000) return false;
    struct Square { uint64_t name; float x[4], y[4]; };
    static std::vector<Square> all;
    all.clear();
    const uint32_t record = model + psx_mod_read_half(model + 6), squares = model + psx_mod_read_half(model + 8), corners = model + psx_mod_read_half(model + 10);
    const uint32_t shared = model + psx_mod_read_half(model + 12), lent = model + psx_mod_read_half(model + 16);
    for (uint32_t p = 0; p < parts; p++) {
        const uint32_t part = record + 16 * p, at = matrices + 0x38 * p + 0x18;
        if (psx_mod_read_byte(part + 1) & 1) continue; /* out of sight */
        const int own = psx_mod_read_byte(part + 3), both = psx_mod_read_byte(part + 4), corner = psx_mod_read_byte(part + 5);
        float m[9], move[3], x[256], y[256];
        for (uint32_t i = 0; i < 9; i++) m[i] = (float)half(at + 2 * i) / 4096;
        for (uint32_t i = 0; i < 3; i++) move[i] = (float)(int32_t)psx_mod_read_word(at + 0x14 + 4 * i);
        for (int i = 0; i < std::max(corner, both); i++) {
            if (i < both) {                            /* the game has kept these: other parts need them too */
                const uint32_t which = i < own ? psx_mod_read_half(part + 14) + i : psx_mod_read_half(lent + 2 * (psx_mod_read_half(part + 10) + i - own));
                x[i] = (float)half(shared + 4 * which);
                y[i] = (float)half(shared + 4 * which + 2);
                continue;
            }
            const uint32_t from = corners + 4 * (psx_mod_read_half(part + 12) + i - both);
            const float v[] = {(float)(int8_t)psx_mod_read_byte(from) * 4, (float)(int8_t)psx_mod_read_byte(from + 1) * 4, (float)(int8_t)psx_mod_read_byte(from + 2) * 4};
            float s[3];
            for (int k = 0; k < 3; k++) s[k] = m[3 * k] * v[0] + m[3 * k + 1] * v[1] + m[3 * k + 2] * v[2] + move[k];
            const float size = s_screen[2] / std::max(s[2], 1.0f);
            x[i] = s_screen[0] + s[0] * size;
            y[i] = s_screen[1] + s[1] * size;
        }
        for (uint32_t i = 0; i < psx_mod_read_byte(part + 2); i++) {
            Square s{PART | mix(mix(0x60, who), p << 16 | i) >> 4, {}, {}};
            for (uint32_t k = 0; k < 4; k++) {
                const uint32_t c = psx_mod_read_byte(squares + 20 * (psx_mod_read_half(part + 6) + i) + k);
                s.x[k] = x[c];
                s.y[k] = y[c];
            }
            all.push_back(s);
        }
    }
    static std::vector<uint64_t> names;
    names.clear();
    size_t next = 0;
    for (uint32_t at = first; at < end; at += kFace) {
        float least = 16;                              /* of eight numbers together: rounding, not another square */
        size_t best = all.size();
        for (size_t i = next; i < all.size(); i++) {
            float d = 0;
            for (uint32_t k = 0; k < 4; k++) d += std::fabs(all[i].x[k] - (float)half(at + 8 + 12 * k)) + std::fabs(all[i].y[k] - (float)half(at + 10 + 12 * k));
            if (d < least) least = d, best = i;
        }
        if (best == all.size()) return false;
        names.push_back(all[best].name);
        next = best + 1;                               /* they come in the order of the model */
    }
    for (size_t i = 0; i < names.size(); i++) psx_mod_draw_owner_range(first + kFace * (uint32_t)i, first + kFace * (uint32_t)(i + 1), names[i], 0);
    return true;
}

uint32_t s_thing, s_thing_first;
bool s_things;

/* Most things are one stiff piece: a list of squares of 24 bytes (four corners of 4 bytes, then their places in the texture),
 * drawn by a function that leaves out what cannot be seen and keeps no number either. What it drew is a part of that list, in
 * the same order and with the same places in the texture; among the ways to pick such a part, the right one lies nearest to
 * where the corners must be on the screen. Some of them sway, so near is not the same as there. */
constexpr uint32_t kStiff = 0x80148EFC, kStiffModel = kScratch + 0xF0;

bool stiff_squares(uint32_t who, uint32_t first, uint32_t end, const uint32_t *turn) {
    const uint32_t model = psx_mod_read_word(kStiffModel);
    if (end <= first || (end - first) % kFace || model < 0x80010000 || model >= 0x80200000) return false;
    const uint32_t drawn = (end - first) / kFace, squares = psx_mod_read_half(model);
    if (drawn > squares || squares > 1024 || (uint64_t)drawn * squares > 200000) return false;
    struct Square { uint64_t texture; float x[4], y[4]; };
    static std::vector<Square> all;
    all.clear();
    const auto part = [turn](int i) { return (float)(int16_t)(turn[i / 2] >> 16 * (i % 2)) / 4096; };
    for (uint32_t i = 0; i < squares; i++) {
        const uint32_t at = model + 8 + 24 * i;
        Square s;
        s.texture = (uint64_t)psx_mod_read_word(at + 16) << 32 | psx_mod_read_word(at + 20);
        for (uint32_t k = 0; k < 4; k++) {
            float v[3], to[3];
            for (uint32_t n = 0; n < 3; n++) v[n] = (float)(int8_t)psx_mod_read_byte(at + 4 * k + n) * 16;
            for (int n = 0; n < 3; n++) to[n] = part(3 * n) * v[0] + part(3 * n + 1) * v[1] + part(3 * n + 2) * v[2] + (float)(int32_t)turn[5 + n];
            const float size = s_screen[2] / std::max(to[2], 1.0f);
            s.x[k] = s_screen[0] + to[0] * size;
            s.y[k] = s_screen[1] + to[1] * size;
        }
        all.push_back(s);
    }
    /* the nearest part of the list, for ever more of what was drawn */
    constexpr float kNone = 1e30f;
    static std::vector<float> cost;                    /* [i][j]: the first i drawn are among the first j of the list */
    const size_t wide = squares + 1;
    cost.assign((drawn + 1) * wide, kNone);
    std::fill(cost.begin(), cost.begin() + (long)wide, 0.0f);
    for (uint32_t i = 1; i <= drawn; i++) {
        const uint32_t at = first + kFace * (i - 1);
        const uint64_t texture = (uint64_t)((uint32_t)psx_mod_read_half(at + 24) << 16 | psx_mod_read_half(at + 12)) << 32 | ((uint32_t)psx_mod_read_half(at + 48) << 16 | psx_mod_read_half(at + 36));
        float x[4], y[4];
        for (uint32_t k = 0; k < 4; k++) x[k] = (float)half(at + 8 + 12 * k), y[k] = (float)half(at + 10 + 12 * k);
        for (uint32_t j = i; j <= squares; j++) {
            float &now = cost[i * wide + j], before = cost[(i - 1) * wide + j - 1];
            now = cost[i * wide + j - 1];
            const Square &s = all[j - 1];
            if (before >= kNone || s.texture != texture) continue;
            float d = 0;
            for (int k = 0; k < 4; k++) d += std::fabs(s.x[k] - x[k]) + std::fabs(s.y[k] - y[k]);
            now = std::min(now, before + std::min(d, 4096.0f));
        }
    }
    if (cost[drawn * wide + squares] >= kNone) return false;
    for (uint32_t i = drawn, j = squares; i; j--) {
        if (cost[i * wide + j] == cost[i * wide + j - 1]) continue;
        i--;                                           /* number i was drawn as square j - 1 */
        psx_mod_draw_owner_range(first + kFace * i, first + kFace * (i + 1), PART | mix(mix(0x61, who), j - 1) >> 4, 0);
    }
    return true;
}

void thing_done() {
    const uint32_t end = psx_mod_read_word(kMapPacket);
    if (s_thing && end > s_thing_first && !exact_squares(s_thing, s_thing_first, end)) {
        s_guessed++;
        faces(s_thing, s_thing_first, end);
    } else if (s_thing && end > s_thing_first) s_exact_things++;
    s_thing_first = end;
}

int thing(CPUState *cpu) {
    if (!s_things) return 0;
    thing_done();
    s_thing = cpu->gpr[4];
    return 0;
}

int stiff(CPUState *cpu) {
    if (!s_things) return 0;
    const uint32_t who = cpu->gpr[4], first = psx_mod_read_word(kMapPacket);
    uint32_t turn[8];
    for (int i = 0; i < 8; i++) turn[i] = cpu->gte_ctrl[i];
    func_override_call_original(cpu);
    const uint32_t end = psx_mod_read_word(kMapPacket);
    if (first == s_thing_first && who == s_thing && stiff_squares(who, first, end, turn)) s_thing_first = end;
    return 1;
}

int things(CPUState *cpu) {
    if (!psx_mod_draw_interpolation_active()) return 0;
    for (int i = 0; i < 2; i++) s_screen[i] = (float)(int32_t)cpu->gte_ctrl[24 + i] / 65536;
    s_screen[2] = (float)(uint16_t)cpu->gte_ctrl[26];
    s_things = true;
    s_thing = 0;
    func_override_call_original(cpu);
    thing_done();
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
        func_override_add("bof4.smooth.floors", kFloors, map_part<kFloors>, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.walls", kWalls, map_part<kWalls>, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.model", kModel, map_part<kModel>, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.square", kSquare, square, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.things", kThings, things, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.thing", kThing, thing, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.stiff", kStiff, stiff, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.sprite", kSprite, sprite, FO_CREDIT_SELF);
        func_override_add("bof4.smooth.send", kDrawList, send, FO_CREDIT_SELF);
    }
} s_register;

}  // namespace
