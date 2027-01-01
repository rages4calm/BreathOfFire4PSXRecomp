/* Smooth motion: the game draws 30 pictures a second, the toolkit draws those in between ([video] smooth_motion). For
 * that it has to know what is the same thing in two pictures, and here everything gets its name.
 *
 * Every square of the ground, of a wall and of a model passes one small function of the game on its way to the screen, the
 * place for effects such as waves. There the game's own number of that square is at hand, and that is its name. A door or a
 * chest does not pass there: which square is which is worked out from the model and its place in the world. Never guess it
 * from how things look: neighbours have the same picture, and a wrong partner bends the walls. A character is a few squares,
 * other ones at each picture of its walk: it moves as a whole. Letters, windows and menus stay unnamed, as the newer picture
 * has them. Addresses of functions are from the documentation of bof4-recomp and from the game's code. */
#include "bof4_where.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "bof4_light.h"
#include "bof4_options.h"
#include "bof4_room.h"
#include "bof4_scene.h"
#include "bof4_walls.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"
#include "pgxp.h"

extern "C" int gpu_texture_correction_enabled(void);      /* gpu.h: straight textures are on */

namespace {

constexpr uint32_t kScratch = 0x1F800000;
constexpr uint32_t kMapPacket = kScratch + 0x6C;       /* the next free packet for tiles and models */
constexpr uint32_t kFloors = us(0x80143958), kWalls = us(0x80144800);          /* draw the listed tiles: first the ground, then what stands up */
constexpr uint32_t kSquare = us(0x8014BC44), kEffect = kScratch + 0xA8;    /* every square passes here if a map effect is on; its number, 0 for none */
constexpr uint32_t kTile = kScratch + 0xF8, kWall = kScratch + 0xFC, kModelFace = kScratch + 0x104, kTilePlace = kScratch + 0x40;
constexpr uint32_t kModel = us(0x80145D90), kPlaced = kScratch + 0x108;    /* draws one model of the map, this one */
constexpr uint32_t kThings = us(0x80145958), kThing = us(0x80146FA0);          /* doors, chests and the like: draws them all; begins with one */
constexpr uint32_t kSprite = us(0x8014193C), kPacket = us(0x80116CC0);         /* draws one person; the next free packet for these */
constexpr uint32_t kShadows = us(0x80118BB0), kShadowsEnd = kShadows + 35 * 52;
constexpr uint32_t kDrawList = us(0x8016C034);             /* DrawOTagEnv: sends the picture */
constexpr uint32_t kTail = us(0x8017C388);                 /* the library ends every picture with a copy of two dots onto themselves */
constexpr uint32_t kMode = us(0x80114850), kMap = us(0x8011C944);
constexpr uint32_t kFace = 52;                         /* a square of a map or model: POLY_GT4 */
enum : uint64_t { SQUARE = 1ull << 60, GUESSED = 2ull << 60, PART = 3ull << 60 };

uint32_t s_picture = 2;
std::unordered_set<uint32_t> s_named;                  /* the packets of this picture that have a name */
constexpr int kFar = 48;                               /* a person or a guessed face that went farther in one picture is somewhere else, not on its way */

int half(uint32_t at) { return (int16_t)psx_mod_read_half(at); }

enum { FIELD = 2, BATTLE = 5 };                            /* what kMode says */

/* --- the map: ground, walls and models ------------------------------------------------------------------------------------ */
uint32_t s_drawer, s_first;                            /* which of the three is at work; where the square before begins */
uint64_t s_square;                                     /* and its name */

uint64_t mix(uint64_t h, uint32_t v) { return (h ^ v) * 0x9E3779B97F4A7C15ull ^ h >> 29; }

void name_faces(uint32_t first, uint32_t end, uint64_t name) {
    psx_mod_draw_owner_range(first, end, name, 0);
    for (uint32_t at = first; at < end; at += kFace) s_named.insert(at);
}

/* The ground right in front of the camera goes far from one picture to the next, up to hundreds of dots. That is no reason to stop
 * following it. A cut is: the ground in sight jumps, and did not move nearly as fast before. */
struct Spot { int x, y; };
std::unordered_map<uint64_t, Spot> s_ground, s_ground_before;
int s_pace;                                            /* how far the ground went last time, the middle one of all squares */

bool camera_cut() {
    static std::vector<int> ways;
    ways.clear();
    for (const auto &[name, now] : s_ground) {
        const auto it = s_ground_before.find(name);
        if (it == s_ground_before.end()) continue;
        const auto sight = [](const Spot &s) { return s.x > -120 && s.x < 440 && s.y > -20 && s.y < 260; };
        if (sight(now) || sight(it->second)) ways.push_back(std::max(std::abs(now.x - it->second.x), std::abs(now.y - it->second.y)));
    }
    const bool none = ways.empty() && !s_ground.empty() && !s_ground_before.empty();
    int pace = 0;
    if (!ways.empty()) {
        std::nth_element(ways.begin(), ways.begin() + (long)(ways.size() / 2), ways.end());
        pace = ways[ways.size() / 2];
    }
    const bool cut = none || (pace > kFar && pace > 2 * s_pace + kFar / 2);
    s_pace = pace;
    s_ground_before.swap(s_ground);
    s_ground.clear();
    return cut;
}

void look();
/* The squares of the map in a picture, by name: those that came alone in a packet. */
struct Seen { uint32_t at, corner[4]; };
std::unordered_map<uint64_t, Seen> s_seen, s_seen_before;

void square_done() {
    const uint32_t end = psx_mod_read_word(kMapPacket);
    if (s_square && end == s_first + kFace) s_seen[s_square] = {s_first, {psx_mod_read_word(s_first + 8), psx_mod_read_word(s_first + 20), psx_mod_read_word(s_first + 32), psx_mod_read_word(s_first + 44)}};
    if (s_square && s_drawer != kModel && end > s_first) s_ground[s_square] = {half(s_first + 8), half(s_first + 10)};
    if (s_square && end > s_first && end - s_first <= 8 * kFace) name_faces(s_first, end, s_square);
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

/* The map may have 1024 pieces in a picture. Ground and walls come first, so where a very wide picture needs more (Kyria at 48:9),
 * trees and roofs were missing. The game can go on in a second place, for 450 more, which only few maps have. */
constexpr uint32_t kPieces = 0x1F800076, kSecond = 0x1F800080, kRooms = us(0x80024000), kRoom = 0x9000, kPiece = 52,
                   kMapRooms = us(0x8011E168), kListBusy = 0x1F8010A8;     /* the map's own two rooms, one for each picture; bit 24: a list is being read */
uint32_t s_room_used = kRoom, s_lent = 0;
void more_pieces() {
    s_lent = 0;
    /* Where the last picture had its first 1024 is free as soon as the graphics chip has read them. */
    if (psx_mod_widescreen_view_x_margin() > 0 && !(psx_mod_read_word(kListBusy) & 0x01000000)) {
        psx_mod_write_half(kPieces, 0x800);
        psx_mod_write_word(kSecond, kMapRooms + 0x400 * kPiece * (psx_mod_read_byte(us(0x80114A04)) ? 0u : 1u));
        return;
    }
    /* Or else the end of the room for people and effects, as much as the last pictures left free and 4 KB less. */
    if (psx_mod_read_half(kPieces) != 0x400 || s_room_used + 0x1000 + kPiece > kRoom) return;
    const uint32_t more = std::min<uint32_t>((kRoom - 0x1000 - s_room_used) / kPiece, 600);
    s_lent = bof4_room_end() - more * kPiece;
    psx_mod_write_half(kPieces, (uint16_t)(0x400 + more));
    psx_mod_write_word(kSecond, s_lent);
}
/* Before the picture is sent. False: people and effects suddenly needed so much more that they wrote over pieces of the map. */
bool room_fits() {
    const uint32_t end = psx_mod_read_word(kPacket);
    const bool fits = !s_lent || psx_mod_read_half(0x1F800064) <= 0x400 || end - s_lent - 1 >= kRoom;
    s_room_used = std::max((end - kRooms) % kRoom, s_room_used - std::min(s_room_used, 1024u));      /* within a second after a fight */
    return fits;
}

template <uint32_t drawer> int map_part(CPUState *cpu) {
    if (drawer == kFloors) { more_pieces(); bof4_light_map(); look(); }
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
    if (std::max(std::abs(mx), std::abs(my)) > 4 * kFar) was.clear();
    for (Face &f : now) {
        Face *best = nullptr;
        int near = 4 * 24;                             /* the sums are of four corners */
        for (Face &o : was)
            if (o.name && o.texture == f.texture)
                if (const int d = std::abs(f.x - o.x - mx) + std::abs(f.y - o.y - my); d < near) near = d, best = &o;
        f.name = best ? best->name : ++s_names;
        if (best) best->name = 0;                      /* taken */
        name_faces(f.at, f.at + kFace, GUESSED | f.name);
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
    for (size_t i = 0; i < names.size(); i++) name_faces(first + kFace * (uint32_t)i, first + kFace * (uint32_t)(i + 1), names[i]);
    return true;
}

uint32_t s_thing, s_thing_first;                       /* the thing at work, by its name below; where its squares begin */

/* A record is not a name: where many things come and go, such as the slopes of the sandflier's race, the game puts others into the
 * same records. A thing that stands still is known by its model and its place, one that moves by its record. */
struct Known { uint32_t picture, model, x, y, z, name; };
std::unordered_map<uint32_t, Known> s_known, s_known_now;      /* by record, in the picture before and in this one */
uint32_t s_thing_names;

uint32_t who_is(uint32_t record) {
    const uint32_t kind = psx_mod_read_byte(record + 0x54), own = kind == 255 ? psx_mod_read_word(record + 0x80) : 0;
    Known now{s_picture, kind << 24 ^ own, psx_mod_read_word(record + 0xC), psx_mod_read_word(record + 0x10), psx_mod_read_word(record + 0x14), 0};
    const auto same = [&](const Known &k) { return k.picture + 1 == s_picture && k.model == now.model && k.x == now.x && k.y == now.y && k.z == now.z; };
    const auto own_record = s_known.find(record);
    if (own_record != s_known.end() && same(own_record->second)) now.name = own_record->second.name;
    for (auto it = s_known.begin(); !now.name && it != s_known.end(); ++it) if (same(it->second)) now.name = it->second.name;
    if (!now.name && own_record != s_known.end() && own_record->second.picture + 1 == s_picture && own_record->second.model == now.model) {
        const Known &k = own_record->second;
        const auto near = [](uint32_t a, uint32_t b) { return std::abs((int64_t)(int32_t)a - (int32_t)b) < 0x10000; };       /* half a square of the ground */
        if (near(k.x, now.x) && near(k.y, now.y) && near(k.z, now.z)) now.name = k.name;
    }
    if (!now.name) now.name = ++s_thing_names;
    s_known_now[record] = now;
    return now.name;
}
bool s_things;
uint32_t s_record;

/* Most things are one stiff piece: a list of squares of 24 bytes (four corners of 4 bytes, then their places in the texture),
 * drawn by a function that leaves out what cannot be seen and keeps no number either. What it drew is a part of that list, in
 * the same order and with the same places in the texture; among the ways to pick such a part, the right one lies nearest to
 * where the corners must be on the screen. Some of them sway, so near is not the same as there. */
constexpr uint32_t kStiff = us(0x80148EFC), kStiffModel = kScratch + 0xF0;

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
        name_faces(first + kFace * i, first + kFace * (i + 1), PART | mix(mix(0x61, who), j - 1) >> 4);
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
    s_record = cpu->gpr[4];
    s_thing = who_is(s_record);
    return 0;
}

int stiff(CPUState *cpu) {
    if (!s_things) return 0;
    const uint32_t who = cpu->gpr[4], first = psx_mod_read_word(kMapPacket);
    uint32_t turn[8];
    for (int i = 0; i < 8; i++) turn[i] = cpu->gte_ctrl[i];
    func_override_call_original(cpu);
    const uint32_t end = psx_mod_read_word(kMapPacket);
    if (first == s_thing_first && who == s_record && stiff_squares(s_thing, first, end, turn)) s_thing_first = end;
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
    s_known.swap(s_known_now);
    s_known_now.clear();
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
void exact_corners(const PGXPNativeWord &place, uint32_t record, uint32_t first, uint32_t end, bool upright) {
    uint32_t piece = psx_mod_read_word(record + 0x20) + (uint16_t)half(record + 0x2E);
    const int pieces = psx_mod_read_byte(piece++), flip = psx_mod_read_byte(record + 0xD);
    const bool sized = psx_mod_read_byte(record + 0xF) != 0, straight = gpu_texture_correction_enabled();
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
            if (upright)                               /* the light has to know where they stand */
                if ((corner.word.z = bof4_light_far(corner.word.y16 / 65536.0, place.word.y16 / 65536.0, place.word.z))) corner.word.flags |= PGXP_F_VZ;
            pgxp_native_publish_words(&at, &corner, 1);
        }
        /* A mirrored picture counts its dots downwards, from the last one to the one before the first: that suits the console, which looks at
         * the corner of a dot. For flat pictures the renderer puts that right, for those with a distance it does not: everybody who looks
         * right stood a dot too far left, with a sliver of the next picture on the sheet beside him. */
        for (uint32_t side = 0; side < 2; side++) {
            uint8_t place_[4], last = 0;
            for (uint32_t k = 0; k < 4; k++) last = std::max(last, place_[k] = psx_mod_read_byte(first + 12 + 8 * k + side));
            if (upright && straight && flip >> side & 1 && last < 255) for (uint32_t k = 0; k < 4; k++) psx_mod_write_byte(first + 12 + 8 * k + side, (uint8_t)(place_[k] + 1));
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
    const bool upright = exact && !shadow && bof4_light_needed() && s_exact.word.flags & PGXP_F_VZ;
    if (exact) exact_corners(s_exact, record, first, end, upright);
    static double s_wide;
    if (!shadow) {
        s_wide = 0;
        for (uint32_t at = first; at < end && end - first < 0x4000; at += 40) for (uint32_t k = 8; k < 40; k += 8) s_wide = std::max(s_wide, std::abs(half(at + k) - x / 65536.0));
        if (upright && end > first) bof4_light_who(record, x / 65536.0, y / 65536.0, s_exact.word.z, s_wide);
    } else if (exact && end > first && bof4_light_needed()) bof4_light_shadow(s_last);     /* flames and birds have none */
    Place &p = s_places[who];
    if (p.picture != s_picture) {
        p.known = s_picture - p.picture == 1 && std::max(std::abs(x - p.x), std::abs(y - p.y)) <= kFar * 65536;
        p.dx = p.known ? x - p.x : 0;
        p.dy = p.known ? y - p.y : 0;
        p.x = x;
        p.y = y;
        p.picture = s_picture;
    }
    if (end > first && end - first < 0x4000 && psx_mod_draw_interpolation_active()) {
        psx_mod_draw_owner_moved(first, end, p.dx, p.dy);
        for (uint32_t at = first; at < end; at += 40) s_named.insert(at);
    }
    bof4_walls_person(record, first, end);
    return 1;
}

/* --- the sky ---------------------------------------------------------------------------------------------------------- */

/* It moves as one piece, and so does fog or snow in front of a map. How far: the way that takes the most of its pieces to one with the
 * same picture; where a sky repeats, several ways do, and it is the one most like last time. */
void sky() {
    struct Part { uint64_t picture; int x, y; };
    struct Sheet { std::vector<Part> parts; int x = 0, y = 0; };
    static std::vector<Sheet> before;
    std::vector<Sheet> all;
    for (const auto &pieces : bof4_picture_sky()) {
        Sheet now;
        for (const Bof4Sky &p : pieces) now.parts.push_back({(uint64_t)p.page << 32 | psx_mod_read_word(p.at + 12), half(p.at + 8), half(p.at + 10)});
        const Sheet was = all.size() < before.size() ? before[all.size()] : Sheet{};
        std::unordered_map<uint32_t, int> ways;        /* and how many pieces go it */
        if (now.parts.size() <= 128 && was.parts.size() <= 128)
            for (const Part &n : now.parts) for (const Part &b : was.parts) if (n.picture == b.picture) ways[(uint32_t)(n.x - b.x) << 16 | (uint16_t)(n.y - b.y)]++;
        int most = 0, near = kFar * 2;
        for (const auto &[way, count] : ways) most = std::max(most, count);
        for (const auto &[way, count] : ways) {
            const int dx = (int16_t)(way >> 16), dy = (int16_t)way, off = std::abs(dx - was.x) + std::abs(dy - was.y);
            if (count * 2 >= most && off < near) near = off, now.x = dx, now.y = dy;
        }
        if (near < kFar * 2)
            for (const Bof4Sky &p : pieces) s_named.insert(p.at), psx_mod_draw_owner_moved(p.at, p.at + 4 + 4 * psx_mod_read_byte(p.at + 3), now.x * 65536, now.y * 65536);
        all.push_back(std::move(now));
    }
    before.swap(all);
}

/* --- the rest --------------------------------------------------------------------------------------------------------- */

/* Light, smoke, windows, a big monster and whatever else a map or a fight draws with code of its own. What is of one kind and shows the same picture
 * is written in the same order every time. So the first is the first and the second the second, as long as there are as many as
 * before and none went far.
 *
 * Letters, numbers and icons are pictures too, and the next text may well have as many e's as this one. The frame around what is
 * chosen jumps from line to line and is as long as each of them. So letters, the parts of windows and upright rectangles of one colour
 * glide only together: at least four the same way, as when a window moves.
 *
 * The sea or the ground of a great spell is many squares with the same picture. It runs on and jumps back a step where nobody can see it.
 * Then some squares seem to glide back and the others went too far for that, so black gaps opened between them. Such squares that
 * touch glide together or not at all. */
constexpr uint32_t kLetters = 0x00F, kWindows = 0x00D;     /* the pages with letters and icons, and with the parts of windows */
constexpr uint32_t kNumbersFrom = 184, kNumbersTo = 220;   /* the numbers that jump up in a fight, on the first of the two */
constexpr int kTogether = 4;
constexpr size_t kPattern = 8;                             /* so many with the same picture are a pattern */

struct Loose { uint32_t at, end; int corners, x[4], y[4]; bool text, window, stays; };
struct Tile { Loose *now; const Loose *was; };             /* a square of a pattern, and where it was, if it was anywhere near */

void keep_whole(std::vector<Tile> &tiles) {
    const auto place = [](const Loose &l, int c) { return (uint32_t)l.x[c] << 16 | (uint16_t)l.y[c]; };
    std::unordered_map<uint32_t, std::vector<std::pair<size_t, int>>> meet;
    std::vector<size_t> next;
    for (size_t i = 0; i < tiles.size(); i++) {
        for (int c = 0; c < tiles[i].now->corners; c++) meet[place(*tiles[i].now, c)].push_back({i, c});
        if (!tiles[i].was) tiles[i].now->stays = true, next.push_back(i);
    }
    const auto way = [&](const std::pair<size_t, int> &p) {        /* that this corner of it goes */
        const Tile &t = tiles[p.first];
        return t.now->stays ? Spot{0, 0} : Spot{t.now->x[p.second] - t.was->x[p.second], t.now->y[p.second] - t.was->y[p.second]};
    };
    const auto stay = [&](size_t i) { if (!tiles[i].now->stays) tiles[i].now->stays = true, next.push_back(i); };
    const auto look = [&](const std::vector<std::pair<size_t, int>> &here) {
        const Spot first = way(here[0]);
        for (const auto &p : here) {
            const Spot w = way(p);
            if (std::abs(w.x - first.x) > 1 || std::abs(w.y - first.y) > 1) { for (const auto &q : here) stay(q.first); return; }
        }
    };
    for (const auto &[at, here] : meet) look(here);
    while (!next.empty()) {
        const Loose &one = *tiles[next.back()].now;
        next.pop_back();
        for (int c = 0; c < one.corners; c++) look(meet[place(one, c)]);
    }
}

void rest(uint32_t list) {
    using Kinds = std::unordered_map<uint64_t, std::vector<Loose>>;
    static Kinds before;
    Kinds now;
    uint32_t page = 0;
    const bool fight = psx_mod_read_half(kMode) == BATTLE;
    for (int i = 0; i < 20000; i++) {
        const uint32_t at = us(0x80000000) | (list & 0xFFFFFC), tag = psx_mod_read_word(at), length = tag >> 24;
        const uint32_t code = length ? psx_mod_read_byte(at + 7) : 0;
        /* A stove in a shop of Sarai has a face with no picture of its own: it shows what lies where the finished pictures are.
         * It is hidden behind the others, and no picture can be drawn in between while something reads one. So it goes. */
        if ((code & ~1u) == 0x3C && !(psx_mod_read_half(at + 26) & 0x19F)) {
            const uint32_t place = psx_mod_read_word(at + 8);
            for (uint32_t c = 1; c < 4; c++) psx_mod_write_word(at + 8 + 12 * c, place);
            psx_mod_write_half(at + 26, 5);
        }
        if (code == 0xE1) page = psx_mod_read_word(at + 4) & 0x19F;
        if (code >= 0x20 && code < 0x80 && code >> 5 != 2 && !s_named.count(at)) {
            const bool shape = code < 0x40, picture = code & 4;
            const uint32_t step = shape ? 4 + (picture ? 4 : 0) + (code & 0x10 ? 4 : 0) : 0;
            Loose one{at, at + 4 + 4 * length, shape ? 3 + (int)(code >> 3 & 1) : 1, {}, {}, false};
            uint64_t kind = mix(0x62, code & ~1u);
            for (int c = 0; c < one.corners; c++) {
                const uint32_t corner = at + 8 + step * (uint32_t)c;
                one.x[c] = half(corner), one.y[c] = half(corner + 2);
                if (picture) kind = mix(kind, c < 2 || !shape ? psx_mod_read_word(corner + 4) : psx_mod_read_half(corner + 4));
            }
            const uint32_t from = shape && picture ? psx_mod_read_half(at + 14 + step) & 0x19F : page;
            if (picture) {
                const uint32_t v = psx_mod_read_byte(at + 13);
                one.window = from == kWindows;
                one.text = one.window || (from == kLetters && !(fight && v >= kNumbersFrom && v < kNumbersTo));
            } else {
                one.text = !shape || (one.corners == 4 && one.x[0] == one.x[2] && one.x[1] == one.x[3] && one.y[0] == one.y[1] && one.y[2] == one.y[3]);
            }
            if (4 + 4 * length <= 56) now[kind].push_back(one);       /* longer: several in one packet */
        }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) break;
        list = tag;
    }
    struct Same { uint64_t kind; std::vector<Loose> *all; const std::vector<Loose> *was; };
    std::vector<Same> same;
    std::unordered_map<uint32_t, int> ways;                /* of letters, and how many go each */
    constexpr uint32_t kBent = 0x80008000;                 /* not every corner goes the same way */
    const auto way = [](const Loose &a, const Loose &b) {
        for (int c = 1; c < a.corners; c++) if (a.x[c] - b.x[c] != a.x[0] - b.x[0] || a.y[c] - b.y[c] != a.y[0] - b.y[0]) return kBent;
        return (uint32_t)(a.x[0] - b.x[0]) << 16 | (uint16_t)(a.y[0] - b.y[0]);
    };
    static std::vector<Tile> tiles;
    tiles.clear();
    bool grows = false;                                    /* a window opens or closes: then its parts do not go the same way */
    for (auto &[kind, all] : now) {
        std::sort(all.begin(), all.end(), [](const Loose &a, const Loose &b) { return a.at < b.at; });       /* as they were written */
        const auto it = before.find(kind);
        const bool pattern = all.size() >= kPattern && !all[0].text;
        if (it == before.end() || it->second.size() != all.size()) {
            grows |= all[0].window;
            if (pattern) for (Loose &one : all) tiles.push_back({&one, nullptr});
            continue;
        }
        bool near = true;
        for (size_t i = 0; i < all.size() && near; i++)
            for (int c = 0; c < all[i].corners; c++)
                near &= std::abs(all[i].x[c] - it->second[i].x[c]) <= kFar && std::abs(all[i].y[c] - it->second[i].y[c]) <= kFar;
        if (pattern) for (size_t i = 0; i < all.size(); i++) tiles.push_back({&all[i], near ? &it->second[i] : nullptr});
        if (!near) continue;
        same.push_back({kind, &all, &it->second});
        for (size_t i = 0; i < all.size(); i++) if (all[i].text) { const uint32_t w = way(all[i], it->second[i]); ways[w]++; grows |= all[i].window && w == kBent; }
    }
    keep_whole(tiles);
    for (const Same &s : same)
        for (size_t i = 0; i < s.all->size(); i++) {
            const Loose &one = (*s.all)[i];
            if (one.stays) continue;
            if (one.text) if (const uint32_t w = way(one, (*s.was)[i]); w && (w == kBent || grows || ways[w] < kTogether)) continue;
            psx_mod_draw_owner_range(one.at, one.end, GUESSED | mix(s.kind, (uint32_t)i) >> 4, 0);
        }
    before.swap(now);
    s_named.clear();
}

/* --- walls that turn away ------------------------------------------------------------------------------------------------- */

/* While the view turns, a narrow wall can be in sight in one picture and show its back in the next. The game leaves it out then, rightly,
 * but half way between the two it is still to be seen, and without it there was a white line down to the sky for a sixtieth of a second.
 * So it stays in the list for one more picture, pressed flat to a line: the picture itself shows nothing of it, the one in between has it
 * half closed. */
Bof4Look s_look{}, s_look_before{};                    /* the cameras of this picture and the last one */
bool s_looked = false;
void look() {                                          /* the game begins to draw the map: only now is the camera sure */
    if (s_looked) return;
    s_looked = true;
    s_look_before = s_look;
    s_look = bof4_scene_look();
}

/* Says exactly where a corner is that we have written in whole dots. Only a word that comes from the toolkit itself is taken, so the one
 * that lies there is asked for first: one of our own making is refused without a word, and the corner stays at its whole dot. */
}
void bof4_exact(uint32_t at, double x, double y, double far) {
    PGXPNativeWord exact{};
    const uint32_t value = psx_mod_read_word(at);
    if (!pgxp_active() || !pgxp_native_capture_words(&at, &value, &exact, 1)) return;
    exact.source = 0;
    exact.word.value = value;
    exact.word.x16 = (int32_t)std::lround(x * 65536), exact.word.y16 = (int32_t)std::lround(y * 65536);
    exact.word.z = (uint16_t)std::clamp(far, 0.0, 65535.0);
    exact.word.projection = {};
    exact.word.flags = PGXP_F_VXY | PGXP_F_DX | PGXP_F_DY;
    if (exact.word.z) exact.word.flags |= PGXP_F_VZ;
    exact.word.valid = 1;
    pgxp_native_publish_words(&at, &exact, 1);
}
namespace {

struct Exact { double x, y, far; };                    /* far 0: not known */
/* Where a corner of the last picture is now, if its exact place is known ("Steady 3D"): back into the world with the old camera, and out again with the new one. */
Exact seen_now(uint32_t at) {
    PGXPNativeWord word{};
    const uint32_t value = psx_mod_read_word(at);
    if (!pgxp_active() || !s_look.good || !s_look_before.good || !pgxp_native_capture_words(&at, &value, &word, 1)) return {};
    if ((word.word.flags & (PGXP_F_VXY | PGXP_F_VZ)) != (PGXP_F_VXY | PGXP_F_VZ) || !word.word.z) return {};
    const auto &o = s_look_before.m, &n = s_look.m;
    const double far = word.word.z;
    const double seen[3] = {(word.word.x16 / 65536.0 - 160) / s_look_before.width * far - s_look_before.move[0], (word.word.y16 / 65536.0 - 120) / s_look_before.width * far - s_look_before.move[1], far - s_look_before.move[2]};
    double in[3], out[3];
    const double whole = o[0][0] * (o[1][1] * o[2][2] - o[1][2] * o[2][1]) - o[0][1] * (o[1][0] * o[2][2] - o[1][2] * o[2][0]) + o[0][2] * (o[1][0] * o[2][1] - o[1][1] * o[2][0]);
    if (std::abs(whole) < 1e-6) return {};
    for (int i = 0; i < 3; i++) {
        const int j = (i + 1) % 3, k = (i + 2) % 3;
        in[i] = s_look_before.at[i] - s_look.at[i];
        for (int r = 0; r < 3; r++) { const int s = (r + 1) % 3, q = (r + 2) % 3; in[i] += (o[s][j] * o[q][k] - o[s][k] * o[q][j]) / whole * seen[r]; }
    }
    for (int i = 0; i < 3; i++) out[i] = n[i][0] * in[0] + n[i][1] * in[1] + n[i][2] * in[2] + s_look.move[i];
    if (out[2] < 32 || out[2] > 65535) return {};
    return {160 + out[0] / out[2] * s_look.width, 120 + out[1] / out[2] * s_look.width, out[2]};
}

/* Puts four corners on one line, the one that goes along between them, so that each moves as little as it can. */
void flat(Exact *c) {
    double x = 0, y = 0, xx = 0, xy = 0, yy = 0;
    for (int i = 0; i < 4; i++) x += c[i].x / 4, y += c[i].y / 4;
    for (int i = 0; i < 4; i++) xx += (c[i].x - x) * (c[i].x - x), xy += (c[i].x - x) * (c[i].y - y), yy += (c[i].y - y) * (c[i].y - y);
    const double turn = std::atan2(2 * xy, xx - yy) / 2, along = std::cos(turn), down = std::sin(turn);
    for (int i = 0; i < 4; i++) {
        const double far = (c[i].x - x) * along + (c[i].y - y) * down;
        c[i].x = x + far * along, c[i].y = y + far * down;
    }
}

void turned_away(uint32_t list) {
    constexpr double kNarrow = 40;                         /* dots; wider ones do not turn round within one picture */
    const auto corner = [](uint32_t word) { return Exact{(double)(int16_t)word, (double)(int16_t)(word >> 16), 0}; };
    const auto side = [](const Exact *c, int i, int j, int k) { return (c[j].x - c[i].x) * (c[k].y - c[i].y) - (c[k].x - c[i].x) * (c[j].y - c[i].y); };
    const auto apart = [](const Exact &a, const Exact &b) { return std::hypot(a.x - b.x, a.y - b.y); };
    struct Gone { uint64_t name; uint32_t was; Exact now[4]; };
    static std::vector<Gone> gone;
    gone.clear();
    const double edge = psx_mod_widescreen_view_x_margin();
    for (const auto &[name, was] : s_seen_before) {
        if (s_seen.count(name)) continue;
        Gone g{name, was.at, {}};
        Exact c[4];
        double longest = 1;
        bool sight = false, known = true;
        for (int i = 0; i < 4; i++) {
            c[i] = corner(was.corner[i]);
            for (int j = 0; j < i; j++) longest = std::max(longest, apart(c[i], c[j]));
            sight |= c[i].x > -edge && c[i].x < 320 + edge && c[i].y > 0 && c[i].y < 240;
        }
        if (!sight || (std::abs(side(c, 0, 1, 2)) + std::abs(side(c, 1, 2, 3))) / 2 / longest > kNarrow) continue;
        for (uint32_t i = 0; i < 4 && known; i++) {
            const uint32_t at = was.at + 8 + 12 * i;
            known = psx_mod_read_word(at) == was.corner[i] && (g.now[i] = seen_now(at)).far > 0;      /* else that picture has been written over */
        }
        if (!known || side(g.now, 0, 1, 2) > 0 || side(g.now, 1, 2, 3) < 0) continue;        /* not its back: left out for another reason */
        flat(g.now);
        gone.push_back(g);
    }
    if (gone.empty()) return;

    /* It is drawn before the same thing as last time. */
    static std::unordered_map<uint32_t, uint64_t> names;
    static std::unordered_map<uint32_t, std::vector<const Gone *>> before;
    names.clear();
    before.clear();
    for (const auto &[name, was] : s_seen_before) names[was.at & 0xFFFFFF] = name;
    size_t left = 0;
    for (const Gone &g : gone) {
        uint32_t at = g.was;
        for (int i = 0; i < 2000; i++) {
            const uint32_t next = psx_mod_read_word(at) & 0xFFFFFF;
            if (next == 0xFFFFFF || next < 0x10000) break;
            at = us(0x80000000) | (next & 0xFFFFFC);
            const auto name = names.find(next);
            const auto it = name == names.end() ? s_seen.end() : s_seen.find(name->second);
            if (it != s_seen.end()) { before[it->second.at & 0xFFFFFF].push_back(&g); ++left; break; }
        }
    }
    uint32_t last = us(0x80000000) | (list & 0xFFFFFC);
    for (int i = 0; i < 20000 && left; i++) {
        const uint32_t next = psx_mod_read_word(last) & 0xFFFFFF;
        if (next == 0xFFFFFF) break;
        if (const auto it = before.find(next); it != before.end())
            for (const Gone *g : it->second) {
                --left;
                const uint32_t mine = psx_mod_read_word(kPacket);
                if (mine + kFace + 0x100 > bof4_room_end()) return;
                psx_mod_write_word(kPacket, mine + kFace);
                for (uint32_t k = 1; k < kFace / 4; k++) psx_mod_write_word(mine + 4 * k, psx_mod_read_word(g->was + 4 * k));
                for (uint32_t k = 0; k < 4; k++) {
                    const uint32_t to = mine + 8 + 12 * k;
                    const Exact &c = g->now[k];
                    psx_mod_write_word(to, (uint32_t)(uint16_t)(int16_t)std::clamp(std::floor(c.x), -1023.0, 1023.0) | (uint32_t)(uint16_t)(int16_t)std::clamp(std::floor(c.y), -1023.0, 1023.0) << 16);
                    bof4_exact(to, c.x, c.y, c.far);
                }
                psx_mod_write_word(mine, 12u << 24 | (psx_mod_read_word(last) & 0xFFFFFF));
                psx_mod_write_word(last, (psx_mod_read_word(last) & 0xFF000000) | (mine & 0xFFFFFF));
                last = mine;
                name_faces(mine, mine + kFace, g->name);
            }
        last = us(0x80000000) | (next & 0xFFFFFC);
    }
}

/* --- the picture ------------------------------------------------------------------------------------------------------ */

/* The two dots are in the corner of the picture on screen, so that copy looks like a change to it, though it changes
 * nothing. While pictures are drawn in between, the command is left empty. */
void tail(bool empty) {
    static const uint32_t copy[] = {us(0x80000000), 0, 0, 0x00010002};
    for (uint32_t i = 0; i < 4; i++)
        if (psx_mod_read_word(kTail + 4 * i) != (empty ? copy[i] : 0)) return;
    for (uint32_t i = 0; i < 4; i++) psx_mod_write_word(kTail + 4 * i, empty ? 0 : copy[i]);
}

int send(CPUState *cpu) {
    if (!room_fits()) { s_seen.clear(); s_looked = false; return 1; }     /* the last picture stays for one more */
    bof4_walls_send(cpu, cpu->gpr[4]);
    bof4_picture_send(cpu->gpr[4]);
    s_lent = 0;
    bof4_light_list();
    bof4_edges_list(cpu->gpr[4]);
    psx_mod_draw_owner_range(0, 0, 0, 0);              /* names nothing: it only says that this game gives names */
    tail(psx_mod_draw_interpolation_active());
    if (!psx_mod_draw_interpolation_active()) return 0;
    static uint32_t place = 0;
    const uint32_t now = (uint32_t)psx_mod_read_half(kMode) << 16 | psx_mod_read_half(kMap);
    sky();
    turned_away(cpu->gpr[4]);
    s_seen_before.swap(s_seen);
    s_seen.clear();
    s_looked = false;
    rest(cpu->gpr[4]);
    psx_mod_draw_interpolation_config(4096, 0, 0);
    const bool cut = camera_cut();
    if (now != place || cut || bof4_picture_loaded()) {
        s_known.clear();
        psx_mod_draw_interpolation_cut();              /* another map, a battle begins, or the camera is somewhere else at once */
        s_groups.clear();
        s_places.clear();
        s_seen_before.clear();
    }
    if (s_groups.size() > 512) std::erase_if(s_groups, [](const auto &g) { return g.second.picture + 1 < s_picture; });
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

void bof4_name(uint32_t first, uint32_t end, uint64_t name) { psx_mod_draw_owner_range(first, end, name, 0); s_named.insert(first); }
uint32_t bof4_room_end(void) { return s_lent ? s_lent : kRooms + kRoom * (psx_mod_read_byte(us(0x80114A04)) + 1u) - 0x34; }
