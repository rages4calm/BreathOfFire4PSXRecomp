/* The picture beyond the PlayStation's: a wide view of the maps and battles.
 *
 * The toolkit draws the strips left and right of the old picture, and [widescreen.cull] in game.toml lets the game send it the
 * tiles, models and people out there. What is left is here: how much of the map the game looks at in the first place. Without
 * a wide picture nothing here does anything. Where the window of tiles is kept is from the documentation of bof4-recomp. */
#include "bof4_where.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <tuple>
#include <unordered_set>
#include <vector>

#include "bof4_camera.h"
#include "bof4_options.h"
#include "bof4_room.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"
#include "pgxp.h"

namespace {

enum { GOING = 1, FIGHT = 5 };
constexpr uint32_t kMode = us(0x80114850);
constexpr uint32_t kCamera = us(0x80138168);               /* +0x7C how far the view reaches to the front and back, +0x7E to the sides */
constexpr double kRound = 6.283185307179586 / 0x1000;  /* one of the game's angles */
constexpr uint32_t kScratch = 0x1F800000;
constexpr uint32_t kCentreX = kScratch + 0x84, kCentreZ = kScratch + 0x86, kReach = kScratch + 0x88, kSide = kScratch + 0x8A,
                   kView = kScratch + 0x8D;            /* bit 0: seen from a corner; bit 1: turned by a quarter */
constexpr uint32_t kRuns = kScratch + 0x90, kNextRun = kScratch + 0xE0, kList = us(0x8017C618), kMostRuns = 64;
constexpr uint32_t kSlanted = us(0x80143654), kStraight = us(0x801437E4);      /* list the tiles to draw, seen from a corner or from a side */
constexpr uint32_t kAddRun = us(0x801434D4);               /* one row of tiles: x from, x to, z, x again, z again */
constexpr uint32_t kDrawTiles = us(0x80143930), kModelReach = us(0x80145B30), kLayer = us(0x80143304);

unsigned s_sent = 2, s_drawn;                            /* pictures so far; the one in which a map was last drawn */
bool s_turning;                                        /* a fight begins, and its map is not there yet */

/* Only maps get the wide view (battles are fought on them): the title, the menus and the movies are made for 4:3. */
int map_on_screen(void) { return s_sent - s_drawn <= 2; }

/* Great spells hide the place and show one of their own. The picture must not shrink for that and grow again in the middle of a fight. */
bool s_fight;                                              /* a fight whose place has been seen */
int wide_scene(void) { return map_on_screen() || s_fight; }

int layer(CPUState *) {
    s_drawn = s_sent;
    s_turning = false;
    return 0;
}

int half(uint32_t at) { return (int16_t)psx_mod_read_half(at); }

/* How far to the sides, for a picture this wide. */
int widened(int side) {
    const int32_t margin = psx_mod_widescreen_view_x_margin();
    return margin > 0 ? (side * (160 + margin) + 159) / 160 : side;
}

/* The game stops drawing a square as soon as it has left the picture. The picture that smooth motion puts in between still
 * needs it for half a step, or a black gap blinks at the edge: so one row more on every side. */
int more(void) { return psx_mod_draw_interpolation_active() ? 1 : 0; }

struct Bof4Run { uint32_t tiles, where; };             /* a row of tiles, as the game lists it: the first one, how many and its place */
std::vector<Bof4Run> s_more, s_beyond;                     /* those its list has no room for, and those beyond the edge of the map; made and used within one picture */

/* The desert the sandflier crosses in the opening is a map of 20 by 20 tiles. The game lays it four times, two by two, and lets it move along
 * below the ship. A picture as wide as three screens looks over the edge of that: there the same map goes on. Not where one looks
 * at the horizon: the sky behind is made for the old edge. */
constexpr uint32_t kMap = us(0x8011C944), kTiles = kScratch + 0xDC, kShiftX = kScratch + 0xD4, kShiftZ = kScratch + 0xD8;
constexpr int kDesert = 20, kFromAbove = 0x900;

bool desert(void) {
    const int map = psx_mod_read_half(kMap);
    return (map == 0x817 || map == 0x81E) && psx_mod_widescreen_view_x_margin() > 0 && psx_mod_read_half(kCamera + 0x24) >= kFromAbove;
}

void beyond(int from, int to, int z) {
    if (!desert()) return;
    static unsigned picture = 0;
    static int left, right, front, back;               /* where the four lie; the one at 0, 0 comes last */
    if (picture != s_sent) picture = s_sent, left = front = 0, right = back = kDesert;
    const int shift_x = half(kShiftX) >> 8, shift_z = half(kShiftZ) >> 8;
    left = std::min(left, shift_x), right = std::max(right, shift_x + kDesert), front = std::min(front, shift_z), back = std::max(back, shift_z + kDesert);
    if (shift_x || shift_z || z < -128 || z > 127) return;
    const uint32_t tiles = psx_mod_read_word(kTiles), at = (uint32_t)((z + 10 * kDesert) % kDesert), first = tiles + psx_mod_read_word(tiles + 8);
    if (psx_mod_read_half(tiles) != kDesert || psx_mod_read_half(tiles + 2) != kDesert ||
        psx_mod_read_word(tiles + psx_mod_read_word(tiles + 4) + 4 * at) != (at * kDesert << 16 | kDesert << 8)) return;       /* a row: its first x, how many, the first of its tiles */
    const auto lay = [&](int a, int b) {
        for (a = std::max(a, -128), b = std::min(b, 127); a <= b;) {
            const int x = (a + 10 * kDesert) % kDesert, n = std::min(b - a + 1, kDesert - x);
            s_beyond.push_back({first + 16 * (at * kDesert + (uint32_t)x), (uint32_t)n | (uint32_t)(a & 0xFF) << 16 | (uint32_t)(z & 0xFF) << 24});
            a += n;
        }
    };
    if (z < front || z >= back) return lay(from, to);
    lay(from, std::min(to, left - 1));
    lay(std::max(from, right), to);
}

void row(CPUState *cpu, int from, int to, int z) {
    if (from > to) return;
    beyond(from, to, z);
    if (psx_mod_read_half(kRuns) >= kMostRuns) {       /* the list is full: keep it here, and start again */
        for (uint32_t i = 0; i < kMostRuns; i++) s_more.push_back({psx_mod_read_word(kList + 8 * i), psx_mod_read_word(kList + 8 * i + 4)});
        psx_mod_write_half(kRuns, 0);
        psx_mod_write_word(kNextRun, kList);
    }
    const uint32_t sp = cpu->gpr[29];
    cpu->gpr[29] = sp - 0x18;
    psx_mod_write_word(sp - 0x18 + 0x10, (uint32_t)z);
    psx_mod_call_guest(cpu, kAddRun, cpu->gpr[31], (uint32_t)from, (uint32_t)to, (uint32_t)z, (uint32_t)from);
    cpu->gpr[29] = sp;
}

int nth(int n) { return n & 1 ? (n + 1) / 2 : -n / 2; }          /* 0, 1, -1, 2, -2 ... */

/* A lower view sees farther. */
double farther(void) {
    const double own = psx_mod_read_half(kCamera + 0x24) - bof4_camera_tilt() - 0x800, now = own + bof4_camera_tilt();
    return std::max(1.0, std::sin(own * kRound) / std::sin(now * kRound));
}

/* The rows in sight from any side, for the free camera: a rectangle on the ground, turned with the view. */
int turned(CPUState *cpu) {
    const double yaw = psx_mod_read_half(kCamera + 0x26) * kRound, sine = std::sin(yaw), cosine = std::cos(yaw), root = std::sqrt(0.5);
    const double reach = half(kReach) * root * farther() + 0.5 + more(), side = widened(half(kSide)) * root + 0.5 + more();
    const int x = half(kCentreX), z = half(kCentreZ), most = (int)(reach * std::abs(cosine) + side * std::abs(sine)) + 1;
    for (int n = 0; n <= 2 * most; n++) {
        const int i = nth(n);
        double from = -1000, to = 1000;
        for (const auto &[along, past, far] : {std::tuple{sine, -i * cosine, reach}, {cosine, i * sine, side}}) {
            if (std::abs(along) < 1e-6) {
                if (std::abs(past) > far) from = 1, to = 0;
                continue;
            }
            const double a = (-far - past) / along, b = (far - past) / along;
            from = std::max(from, std::min(a, b));
            to = std::min(to, std::max(a, b));
        }
        if (from <= to) row(cpu, x + (int)std::ceil(from), x + (int)std::floor(to), z + i);
    }
    return 1;
}

/* The rows of tiles in sight, nearest to the middle first, as the game does it. */
int slanted(CPUState *cpu) {
    s_more.clear(), s_beyond.clear();
    if (bof4_camera_turn() || bof4_camera_tilt()) return turned(cpu);
    if (psx_mod_widescreen_view_x_margin() <= 0 && !more()) return 0;
    const int reach = half(kReach) + more() + (desert() ? 3 : 0), side = widened(half(kSide)) + more(), x = half(kCentreX), z = half(kCentreZ);      /* the far corners of a very wide picture */
    const bool turned = psx_mod_read_byte(kView) & 2;
    for (int n = 0; n <= reach + side; n++) {
        const int i = nth(n);
        const int s = turned ? i : -i;                 /* the sides are where x and z grow together, or apart */
        row(cpu, x + std::max(-reach - s, s - side), x + std::min(reach - s, s + side), z + i);
    }
    return 1;
}

int straight(CPUState *cpu) {
    s_more.clear(), s_beyond.clear();
    if (bof4_camera_turn() || bof4_camera_tilt()) return turned(cpu);
    if (psx_mod_widescreen_view_x_margin() <= 0 && !more()) return 0;
    int reach = ((half(kReach) * 181 + 0x80) >> 8) + more(), side = ((widened(half(kSide)) * 181 + 0x80) >> 8) + more();
    if (psx_mod_read_byte(kView) & 2) std::swap(reach, side);
    const int x = half(kCentreX), z = half(kCentreZ);
    for (int n = 0; n <= 2 * reach; n++) row(cpu, x - side, x + side, z + nth(n));
    return 1;
}

int draw_tiles(CPUState *cpu) {
    static bool within;
    if (within || (s_more.empty() && s_beyond.empty())) return 0;
    within = true;
    const uint32_t last = psx_mod_read_half(kRuns);
    std::vector<Bof4Run> runs(std::move(s_more));
    s_more.clear();
    for (uint32_t i = 0; i < last; i++) runs.push_back({psx_mod_read_word(kList + 8 * i), psx_mod_read_word(kList + 8 * i + 4)});
    runs.insert(runs.end(), s_beyond.begin(), s_beyond.end());         /* last: the game draws no more than so many */
    s_beyond.clear();
    for (size_t at = 0; at < runs.size(); at += kMostRuns) {
        const size_t n = std::min<size_t>(kMostRuns, runs.size() - at);
        for (size_t i = 0; i < n; i++) {
            psx_mod_write_word(kList + 8 * (uint32_t)i, runs[at + i].tiles);
            psx_mod_write_word(kList + 8 * (uint32_t)i + 4, runs[at + i].where);
        }
        psx_mod_write_half(kRuns, (uint16_t)n);
        psx_mod_call_guest(cpu, kDrawTiles, cpu->gpr[31], 0, 0, 0, 0);
    }
    within = false;
    return 1;
}

/* The same for the models that stand on the map; their test wants the reach at least as large as the sides. */
int model_reach(CPUState *) {
    const bool moved = bof4_camera_turn() || bof4_camera_tilt();
    if (psx_mod_widescreen_view_x_margin() <= 0 && !moved && !more()) return 0;
    const bool slant = psx_mod_read_byte(kView) & 1, turned = psx_mod_read_byte(kView) & 2;
    int reach = half(kCamera + 0x7C) + more(), side = widened(half(kCamera + 0x7E)) + more();
    if (moved) reach = side = (int)(std::max(reach * farther(), (double)side) * 1.42);         /* any way round */
    psx_mod_write_half(kCentreX, (uint16_t)(((half(kCamera + 0x3C) + half(kCamera + 0x98)) >> 1) - 0x40));
    psx_mod_write_half(kCentreZ, (uint16_t)(((half(kCamera + 0x40) + half(kCamera + 0x9A)) >> 1) - 0x40));
    reach = std::min(slant ? std::max(reach, side) * 256 : reach * 181, 0x7FFF);
    side = std::min(side * (slant ? 256 : 181), 0x7FFF);
    if (!slant && turned) std::swap(reach, side);
    psx_mod_write_half(kReach, (uint16_t)reach);
    psx_mod_write_half(kSide, (uint16_t)side);
    return 1;
}

/* The world map lies in a ring of darkness, which ends a little beyond the old picture. Its outer part, black all over,
 * reaches twice as far for a wide one, three times for one as wide as three screens. */
constexpr uint32_t kRim = us(0x801F3CB8), kPacket = us(0x80116CC0), kFade = 36;    /* in the world map's own code; the next free packet */
constexpr uint32_t kRimIs[] = {code(0x801F3CB8, 0, 0x3C028011), code(0x801F3CB8, 1, 0x90426FAC), code(0x801F3CB8, 2, 0x27BDFFB8), code(0x801F3CB8, 3, 0xAFBF0044)};

int rim(CPUState *cpu) {
    const int margin = psx_mod_widescreen_view_x_margin(), beyond = margin > 320 ? 2 : 1;
    if (margin <= 0) return 0;
    uint32_t at = psx_mod_read_word(kPacket) + 12;     /* first the drawing mode, then 32 times the shade and the black part */
    func_override_call_original(cpu);
    for (const uint32_t end = psx_mod_read_word(kPacket); at + kFade <= end; at += kFade) {
        if (psx_mod_read_byte(at + 7) != 0x3A || (psx_mod_read_word(at + 20) & 0xFFFFFF) != 0xFFFFFF) continue;
        for (const uint32_t corner : {at + 24, at + 32}) {
            psx_mod_write_half(corner, (uint16_t)(half(corner) + beyond * (half(corner) - 160)));
            psx_mod_write_half(corner + 2, (uint16_t)(half(corner + 2) + beyond * (half(corner + 2) - 120)));
        }
    }
    return 1;
}

/* What is painted behind a map goes to a layer of its own. It is made for the old picture: one shade of colour or a bit of water
 * drawn 320 wide, or a sky put together from sprites. The first kind is drawn wider. A sky the game itself repeats is repeated on,
 * and so is the row of grass far away on the plains; any other sky is moved so that it covers the whole picture, and enlarged when
 * it is too narrow for that. */
constexpr uint32_t kAddPiece = us(0x8013AE34);        /* (layer, bytes): hands on the packet at kPacket */
constexpr int kBackdrop = 5, kTallest = 3;                              /* it grows to 3/2 of its height at most, the rest to the sides only */

struct Piece { uint32_t at, page, window; int x, y, w, h; };
std::vector<uint32_t> s_backdrop;                          /* the packets of that layer in this picture */
std::vector<std::vector<Bof4Sky>> s_sky;                   /* the pieces of the sky as they are drawn, then those of each carpet, for smooth motion */
uint32_t s_after[2];                                       /* how the last sprite of the sky left the drawing mode */

uint32_t point(int x, int y) { return (uint32_t)(x & 0xFFFF) | (uint32_t)y << 16; }

struct Room {                                              /* for more packets, behind the last one of the layer */
    uint32_t next = psx_mod_read_word(kPacket), last;
    const uint32_t end = bof4_room_end();
    explicit Room(uint32_t after) : last(after) {}
    ~Room() { psx_mod_write_word(kPacket, next); }
    bool add(std::initializer_list<uint32_t> words) { return add(std::vector<uint32_t>(words)); }
    bool add(const std::vector<uint32_t> &words) {
        const uint32_t size = 4 + 4 * (uint32_t)words.size();
        if (next + size + 0x100 > end) return false;
        psx_mod_write_word(next, (uint32_t)words.size() << 24 | (psx_mod_read_word(last) & 0xFFFFFF));
        psx_mod_write_word(last, (psx_mod_read_word(last) & 0xFF000000) | (next & 0xFFFFFF));
        uint32_t at = next;
        for (const uint32_t word : words) psx_mod_write_word(at += 4, word);
        last = next;
        next += size;
        return true;
    }
};

/* The glow of some spells: tiles of 16 dots that take their picture from the screen itself, the one before this. They go on beyond
 * its right edge, where video memory holds something else. Those are left out, and the ones at both edges are made once more such that
 * the toolkit carries them on into the sides. Only when the game is done: Confuse lays its tiles one behind the other without asking
 * where the next one goes, and must find them as long and as many as it made them. */
uint32_t s_mode[256];                                      /* the drawing mode of each layer */
std::vector<uint32_t> s_glow;

void glow(uint32_t at, uint32_t mode) {
    const int x = half(at + 8);
    if ((mode >> 7 & 3) != 2 || (int)(mode & 0xF) * 64 + psx_mod_read_byte(at + 12) - x) return;         /* the same place of the screen */
    if ((x <= 0 || x + 16 >= 320) && s_glow.size() < 512) s_glow.push_back(at);
}

void widen_glow() {
    for (const uint32_t at : s_glow) {
        if (half(at + 8) < 320) {
            Room room(at);
            if (!room.add({0x64000000 | (psx_mod_read_word(at + 4) & 0x3FFFFFF), psx_mod_read_word(at + 8), psx_mod_read_word(at + 12), 16 << 16 | 16})) continue;
            psx_mod_tag_feedback_rect(room.last);
        }
        psx_mod_write_word(at, psx_mod_read_word(at) & 0xFFFFFF);              /* the tile itself is passed over */
    }
    s_glow.clear();
}

/* A trail: the picture before, laid half and half over the new one in ten strips of 32 dots. The toolkit carries the outer two on. */
void trail(uint32_t at, uint32_t mode) {
    const uint32_t size = psx_mod_read_word(at + 16);
    const int x = half(at + 8), w = (int)(size & 0xFFFF), from = (int)(mode & 0xF) * 64 + psx_mod_read_byte(at + 12);
    if ((mode >> 7 & 3) == 2 && size >> 16 >= 200 && std::abs(from - x) <= 16 && (x <= 0 || x + w >= 320)) psx_mod_tag_feedback_rect(at);
}

/* The edge of a large piece with four corners that shows the picture before, once more as an upright strip: that the toolkit carries on into
 * the sides. The piece may be turned a little, so the strip also covers what is left open beside it. Returns the last packet. */
uint32_t carry_on(uint32_t at) {
    const auto x = [at](int corner) { return half(at + 8 + 8 * corner); };
    const auto y = [at](int corner) { return half(at + 10 + 8 * corner); };
    const uint32_t page = psx_mod_read_half(at + 22), colour = (psx_mod_read_word(at + 4) & 0x03FFFFFF) | 0x64000000;
    const int first = (int)(page & 0xF) * 64;              /* where its texture begins on the screen */
    Room room(at);
    const auto strip = [&](int from, int to, int corner) {
        const int row = psx_mod_read_byte(at + 13 + 8 * corner);
        if (from < first || to - first > 256 || !room.add({0xE1000000 | (page & 0x9FF)}) ||
            !room.add({colour, point(from, y(corner)), (uint32_t)(row << 8 | (from - first)), (uint32_t)(y(corner + 2) - y(corner)) << 16 | (uint32_t)(to - from)})) return;
        psx_mod_tag_feedback_rect(room.last);
    };
    const auto make_room = [&](int corner, int by) {       /* half over half twice would show as a line */
        for (const int c : {corner, corner + 2}) {
            psx_mod_write_half(at + 8 + 8 * c, (uint16_t)(x(c) + by));
            psx_mod_write_byte(at + 12 + 8 * c, (uint8_t)(psx_mod_read_byte(at + 12 + 8 * c) + by));
        }
    };
    if (const int open = std::max(x(0), x(2)); open < 8 && x(1) > 100) {
        strip(0, std::max(open, 1), 0);
        if (open < 1) make_room(0, 1);
    }
    if (const int open = std::min(x(1), x(3)); open > 312 && x(0) < 220) {
        strip(std::min(open, 319), 320, 1);
        if (open > 319) make_room(1, -1);
    }
    return room.last;
}

/* Fog, a snowstorm: one picture laid side by side over the whole screen, in front of the map. */
struct Carpet { uint32_t layer, picture, size; bool open; std::vector<uint32_t> tiles; };
std::vector<Carpet> s_carpets;

void carpet_piece(uint32_t at, uint32_t layer, uint32_t bytes) {
    const uint32_t code = psx_mod_read_byte(at + 7), size = psx_mod_read_word(at + 16);
    if (code >> 2 != 0x64 >> 2 || bytes != 20 || (size & 0xFFFF) < 64 || size >> 16 < 64) {
        for (Carpet &c : s_carpets) if (c.layer == layer) c.open = false;
        return;
    }
    const uint32_t picture = psx_mod_read_word(at + 12);
    for (Carpet &c : s_carpets)
        if (c.open && c.layer == layer && c.picture == picture && c.size == size && at > c.tiles.back()) return c.tiles.push_back(at);
    if (s_carpets.size() < 16) s_carpets.push_back({layer, picture, size, true, {at}});
}

int add_piece(CPUState *cpu) {
    const bool wide = psx_mod_widescreen_view_x_margin() > 0;
    if (!wide && !psx_mod_draw_interpolation_active()) return 0;
    const uint32_t at = psx_mod_read_word(kPacket), layer = cpu->gpr[4] & 0xFF;
    if (const uint8_t code = psx_mod_read_byte(at + 7); code == 0xE1) s_mode[layer] = psx_mod_read_word(at + 4);
    else if (wide && code >> 2 == 0x7C >> 2 && cpu->gpr[5] == 16) glow(at, s_mode[layer]);
    else if (wide && code >> 2 == 0x64 >> 2 && cpu->gpr[5] == 20) trail(at, s_mode[layer]);
    if (layer != kBackdrop) {
        carpet_piece(at, layer, cpu->gpr[5]);
        return 0;
    }
    if (!s_backdrop.empty() && at <= s_backdrop.back()) s_backdrop.clear();     /* a new picture, or the last one found no room */
    if (s_backdrop.size() < 512) s_backdrop.push_back(at);
    return 0;
}

/* Four corners at the edges of the old picture. */
void widen_quad(uint32_t at, uint32_t code, int margin) {
    const uint32_t step = code == 0x28 ? 4 : code == 0x3C ? 12 : 8;            /* from one corner to the next */
    for (int i = 0; i < 4; i++)
        if (const int x = half(at + 8 + step * i); x != 0 && x != 320) return;
    for (int i = 0; i < 4; i++) psx_mod_write_half(at + 8 + step * i, (uint16_t)(half(at + 8 + step * i) ? 320 + margin : -margin));
    bof4_halves(at + 4, at);
}

/* Tiles side by side, from one edge of the old picture to the other. The last one may be the first once more, cut off where the old
 * picture ends (the sky of the game on the mast): then the whole one goes there. */
void widen_row(uint32_t from, uint32_t to, int margin) {
    const auto corner = [](uint32_t at, int i) { return half(at + 8 + 8 * i); };
    if (corner(from, 0) > 0 || corner(to, 1) < 320) return;
    Room room(to);
    const auto width = [&](uint32_t at) { return corner(at, 1) - corner(at, 0); };
    if (const int on = corner(to, 0) - corner(from, 0); width(to) < width(from) && psx_mod_read_word(to + 12) == psx_mod_read_word(from + 12) &&
        psx_mod_read_half(to + 22) == psx_mod_read_half(from + 22) && width(from) == corner(from, 3) - corner(from, 2)) {
        for (int i = 4; i < 40; i += 4) psx_mod_write_word(to + i, psx_mod_read_word(from + i));
        for (int i = 0; i < 4; i++) psx_mod_write_half(to + 8 + 8 * i, (uint16_t)(corner(from, i) + on));
    }
    if (width(to) < width(from) && (s_fight || corner(from, 0) == 0) && psx_mod_read_word(to + 12) != psx_mod_read_word(from + 12)) return;       /* one picture, larger than a page: see bof4_spells.cpp */
    for (const auto &[at, way] : {std::pair<uint32_t, int>{from, -1}, {to, 1}}) {
        const int upper = way * (corner(at, 1) - corner(at, 0)), lower = way * (corner(at, 3) - corner(at, 2));
        if (upper * way <= 0) return;
        for (int k = 1; way < 0 ? corner(at, 0) + upper * (k - 1) > -margin : corner(at, 1) + upper * (k - 1) < 320 + margin; k++) {
            uint32_t word[9];
            for (int i = 0; i < 9; i++) word[i] = psx_mod_read_word(at + 4 + 4 * i);
            for (int i = 0; i < 4; i++) word[1 + 2 * i] = (word[1 + 2 * i] & 0xFFFF0000) | (uint16_t)(corner(at, i) + k * (i < 2 ? upper : lower));
            if (!room.add({word[0], word[1], word[2], word[3], word[4], word[5], word[6], word[7], word[8]})) return;
            bof4_within_reach(room.last + 4, margin);
        }
    }
}

/* A sky of three or more pieces in one row runs round in a ring: when the first has left the picture, it comes back as the last. The
 * game never lets it end inside the old picture. One that is seen farther left than a piece is wide is a single picture instead. */
bool is_ring(const std::vector<Piece> &sky) {
    static std::unordered_set<uint64_t> single;
    uint64_t which = 0;                                    /* the same whichever comes first */
    for (const Piece &p : sky) {
        if (p.y != sky[0].y || p.w != sky[0].w) return false;
        which += (((uint64_t)p.page << 32 | psx_mod_read_word(p.at + 12)) + 1) * 0x9E3779B97F4A7C15u;
    }
    if (sky[0].x <= -sky[0].w && single.size() < 64) single.insert(which);
    return sky.size() >= 3 && !single.count(which);
}

bool same_picture(const Piece &a, const Piece &b) { return a.page == b.page && psx_mod_read_word(a.at + 12) == psx_mod_read_word(b.at + 12); }

/* The same picture several times side by side: every piece is there once more so many dots further on. One put together from small squares
 * may well use one of them twice, such as plain blue, and does not repeat for that. */
bool is_row(const std::vector<Piece> &sky, int right) {
    for (const Piece &p : sky) {
        const int step = p.x - sky[0].x;
        if (step <= 0 || p.y != sky[0].y || !same_picture(p, sky[0])) continue;
        if (std::all_of(sky.begin(), sky.end(), [&](const Piece &a) {
                return a.x + step >= right || std::any_of(sky.begin(), sky.end(), [&](const Piece &b) { return b.x == a.x + step && b.y == a.y && same_picture(a, b); });
            })) return true;
    }
    return false;
}

/* While smooth motion is on, a sky that repeats goes on beyond the picture, for the picture half a step back. */
void widen_sky(const std::vector<Piece> &sky, int margin, bool ring) {
    const auto &first = sky.front();
    int left = first.x, right = left, top = first.y, bottom = top;
    for (const Piece &p : sky) left = std::min(left, p.x), right = std::max(right, p.x + p.w), top = std::min(top, p.y), bottom = std::max(bottom, p.y + p.h);
    const bool repeats = ring || is_row(sky, right) || is_ring(sky);
    if (more()) margin += repeats ? 64 : margin > 0;
    const int wide = right - left, high = bottom - top, all = 320 + 2 * margin;
    if (margin <= 0 || left > 0 || right < 320 || (left <= -margin && right >= 320 + margin)) return;
    Room room(sky.back().at);
    if (repeats) {
        for (int by = -wide * ((left + margin + wide - 1) / wide); by <= margin + 320 - left; by += wide)
            for (const Piece &p : sky)
                if (by && p.x + by < 320 + margin && p.x + by + p.w > -margin &&
                    !(room.add({0xE1000000 | p.page, p.window}) &&
                      room.add({psx_mod_read_word(p.at + 4), point(p.x + by, p.y), psx_mod_read_word(p.at + 12), psx_mod_read_word(p.at + 16)}))) return;
                else if (by && p.x + by < 320 + margin && p.x + by + p.w > -margin) s_sky[0].push_back({room.last, p.page});
        room.add({s_after[0], s_after[1]});
        return;
    }
    const double grow = std::max(1.0, (double)all / wide), tall = std::min(grow, kTallest / 2.0);
    const double across = wide > 320 ? -left / (double)(wide - 320) : 0, down = high > 240 ? -top / (double)(high - 240) : 0;
    const auto place_x = [&](int x) { return (int)std::lround(-margin - across * (wide * grow - all) + (x - left) * grow); };
    const auto place_y = [&](int y) { return (int)std::lround(-down * (high * tall - 240) + (y - top) * tall); };
    for (const Piece &p : sky) {
        if (grow <= 1) {                               /* all the same way: a dot more or less was a black line between two */
            psx_mod_write_half(p.at + 8, (uint16_t)(place_x(left) + p.x - left));
            continue;
        }
        const int x = place_x(p.x), x2 = place_x(p.x + p.w), y = place_y(p.y), y2 = place_y(p.y + p.h);
        const uint32_t from = psx_mod_read_word(p.at + 12), u = from & 0xFF, v = from >> 8 & 0xFF;
        const uint32_t u2 = std::min(u + p.w, 255u), v2 = std::min(v + p.h, 255u);
        if (y < 240 && y2 > 0 && !room.add({0x2C000000 | (psx_mod_read_word(p.at + 4) & 0x1FFFFFF), point(x, y), from, point(x2, y), p.page << 16 | v << 8 | u2,
                                            point(x, y2), v2 << 8 | u, point(x2, y2), v2 << 8 | u2})) return;
        if (y < 240 && y2 > 0) s_sky[0].push_back({room.last, p.page});
        psx_mod_write_word(p.at, psx_mod_read_word(p.at) & 0xFFFFFF);          /* the sprite itself is passed over */
    }
}

/* The world map's sky runs all the way round in eight parts of 128 dots. The game draws five of them, from the camera's direction: more
 * than the old picture shows, but not enough for a very wide one. The next ones go on to both sides. */
constexpr uint32_t kPanorama = us(0x801F4EE0), kPanoramaIs[] = {code(0x801F4EE0, 0, 0x27BDFF88), code(0x801F4EE0, 1, 0x3C028014), code(0x801F4EE0, 2, 0xAFB00050), code(0x801F4EE0, 3, 0x24508168)}, kPanoramaParts = us(0x801F7558), kPanoramaHeight = us(0x801F760A);
bool s_panorama;

int panorama(CPUState *) {
    s_panorama = true;
    return 0;
}

/* The desert's sky in the opening is a ring of three pieces. The game makes a list of the three and then draws four from it: the last
 * is whatever is left there. The old picture never reaches as far as that one, a wide one does. The first piece may stand a whole
 * width to the left, which is_ring would take for a single picture. One is the night, the other the day. */
constexpr uint32_t kThreeSkies = us(0x801F199C), kThreeSkiesIs[] = {code(0x801F199C, 0, 0x3C028011), code(0x801F199C, 1, 0x90426FAC), code(0x801F199C, 2, 0x27BDFF98), code(0x801F199C, 3, 0xAFBF0064)};
constexpr uint32_t kThreeDaySkies = us(0x801F94C8), kThreeDaySkiesIs[] = {code(0x801F94C8, 0, 0x27BDFF80), code(0x801F94C8, 1, 0x3C028014), code(0x801F94C8, 2, 0xAFB00058), code(0x801F94C8, 3, 0x24508168)};
bool s_three_skies;

int three_skies(CPUState *) {
    s_three_skies = true;
    return 0;
}

void widen_panorama(uint32_t after, int margin) {
    const int turn = (psx_mod_read_half(kCamera + 0x26) & 0xFFF) >> 2, from = -0x60 - (turn & 0x7F), top = half(kPanoramaHeight), side = margin + 64 * more();
    Room room(after);
    for (int i = -8; i < 13; i++) {
        const int x = from + 128 * i, part = ((turn >> 7) - 2 + i) & 7;
        if ((i >= 0 && i < 5) || x + 128 <= -side || x >= 320 + side) continue;
        const auto put = [&](uint32_t window, int y, uint32_t u, uint32_t v, uint32_t high) {
            if (!room.add({0xE100049B, window}) || !room.add({0x64808080, point(x, y), 0x3D400000 | v << 8 | u, high << 16 | 128})) return;
            s_sky[0].push_back({room.last, 0x9B});
        };
        put(0xE20F03DE, top - 0x80, 0, 0, 48);         /* plain sky: 16 dots, again and again */
        if (part == 3 || part == 4) put(0xE2000000, top - 0x60, part == 4 ? 128 : 0, 0xF0, 16);
        put(0xE2000000, top - 0x50, psx_mod_read_byte(kPanoramaParts + 2 * part), psx_mod_read_byte(kPanoramaParts + 2 * part + 1), 80);
    }
    room.add({s_after[0], s_after[1]});
}

void widen_carpet(const Carpet &c, int margin) {
    const int w = (int)(c.size & 0xFFFF), h = (int)(c.size >> 16);
    int left = 32767, right = -32768, top = 32767, bottom = -32768;
    for (const uint32_t at : c.tiles) {
        const int x = half(at + 8), y = half(at + 10);
        left = std::min(left, x), right = std::max(right, x + w), top = std::min(top, y), bottom = std::max(bottom, y + h);
        if ((x - half(c.tiles[0] + 8)) % w || (y - half(c.tiles[0] + 10)) % h) return;
    }
    if (left > 0 || right < 320 || top > 0 || bottom < 240 || (int)c.tiles.size() * w * h != (right - left) * (bottom - top)) return;
    auto &pieces = s_sky.emplace_back();
    for (const uint32_t at : c.tiles) pieces.push_back({at, 0});
    const int side = margin + 64 * more(), up = 64 * more();
    Room room(c.tiles.back());
    const auto low = [&](int from, int step, int to) { return from - step * std::max(0, (from - to + step - 1) / step); };
    for (int y = low(top, h, -up); y < 240 + up; y += h)
        for (int x = low(left, w, -side); x < 320 + side; x += w)
            if (x < left || x >= right || y < top || y >= bottom) {
                if (!room.add({psx_mod_read_word(c.tiles[0] + 4), point(x, y), c.picture, c.size})) return;
                pieces.push_back({room.last, 0});
            }
}

/* A fight begins: the last picture turns away into one colour, each made from the one before, in two large pieces. */
constexpr uint32_t kSwirl = us(0x8018FEC4), kSwirlIs[] = {code(0x8018FEC4, 0, 0x27BDFF70), code(0x8018FEC4, 1, 0xAFB10074), code(0x8018FEC4, 2, 0x00808821), code(0x8018FEC4, 3, 0x00002821)}, kFirst = us(0x8011DED9), kLast = us(0x80116CF4);

int swirl(CPUState *cpu) {
    const int margin = psx_mod_widescreen_view_x_margin();
    if (margin <= 0) return 0;
    s_turning = true;
    func_override_call_original(cpu);
    const uint8_t who = psx_mod_read_byte(kFirst);         /* bit 1: they are first, red; bit 0: the party is, green; none: blue */
    const uint32_t kept = who & 2 ? 0 : who & 1 ? 8 : 16, dark = 0x2A000000 | (0x383838 & ~(0xFFu << kept)) | 8u << kept;
    uint32_t last = us(0x80000000) | psx_mod_read_word(kLast);
    const auto shows = [](uint32_t at) { return psx_mod_read_byte(at + 7) >> 2 == 0x2C >> 2 && (psx_mod_read_half(at + 22) & 0x180) == 0x100; };
    if (shows(last) && shows(last - 40)) carry_on(last - 40), last = carry_on(last);
    Room room(last);
    if (room.add({0xE1000040}))                            /* taken away from what is there: the game forgets its last line */
        for (const auto &[from, to] : {std::pair<int, int>{-margin, 160}, {160, 320 + margin}})        /* the chip draws nothing wider than 1023 dots */
            room.add({dark, point(from, 239), point(to, 239), point(from, 240), point(to, 240)});
    psx_mod_write_word(kLast, room.last);
    return 1;
}

/* Water that a map lays itself, in squares on the ground around the middle of the view. Two maps do, and both leave out each square that is not
 * in the old picture: a wide one showed a black hole with sharp teeth on either side. So here the same squares are laid as wide as the
 * picture. Each has its name, so smooth motion can follow the waves. */
struct Corner { double x, y, z; };
class Ground {                                         /* where a place on the map is in the picture, as the console would work it out */
    double turn[3][3], move[3], middle_x, middle_y;
public:
    double lens, ahead;                                /* the last one: how much a step on the map counts at most into the distance */
    explicit Ground(const CPUState *cpu) {
        for (int i = 0; i < 9; i++) turn[i / 3][i % 3] = (int16_t)(cpu->gte_ctrl[i / 2] >> (i & 1 ? 16 : 0)) / 4096.0;
        for (int i = 0; i < 3; i++) move[i] = (int32_t)cpu->gte_ctrl[5 + i];
        middle_x = (int32_t)cpu->gte_ctrl[24] / 65536.0, middle_y = (int32_t)cpu->gte_ctrl[25] / 65536.0, lens = (uint16_t)cpu->gte_ctrl[26];
        ahead = std::hypot(turn[2][0], turn[2][2]);
    }
    Corner operator()(int x, int y, int z) const {
        const auto along = [&](int i) { return turn[i][0] * x + turn[i][1] * y + turn[i][2] * z + move[i]; };
        const double far = along(2), by = far > 0 ? lens / far : 0;
        return {middle_x + along(0) * by, middle_y + along(1) * by, far};
    }
    double depth(int i, int j) const { return std::abs(turn[2][0] * i + turn[2][2] * j); }
};

void write_corner(uint32_t at, const Corner &c) {
    psx_mod_write_word(at, point((int)std::floor(c.x), (int)std::floor(c.y)));
    if (!pgxp_active()) return;
    PGXPNativeWord exact{};
    exact.word.value = psx_mod_read_word(at);
    exact.word.x16 = (int32_t)std::lround(c.x * 65536), exact.word.y16 = (int32_t)std::lround(c.y * 65536);
    exact.word.z = (uint16_t)std::min(c.z, 65535.0);
    exact.word.flags = PGXP_F_VXY | PGXP_F_VZ | PGXP_F_DX | PGXP_F_DY;
    exact.word.valid = 1;
    pgxp_native_publish_words(&at, &exact, 1);
}

/* All squares in sight. side, ahead: how many to each side of the middle one, and into the distance. */
template <class Height, class Lay> void squares(const Ground &ground, int size, int middle_x, int middle_z, int side, int ahead, Height height, Lay lay) {
    const int edge = 16 + psx_mod_widescreen_view_x_margin() + 32 * more(), over = 16 + 32 * more();
    std::vector<Corner> line((size_t)(2 * side + 2)), next(line.size());
    const auto fill = [&](std::vector<Corner> &to, int j) {
        for (int i = -side; i <= side + 1; i++) {
            const int x = middle_x + i * size, z = middle_z + j * size;
            to[(size_t)(i + side)] = ground(x, height(x, z), z);
        }
    };
    fill(line, -side);
    for (int j = -side; j <= side; j++, line.swap(next)) {
        fill(next, j + 1);
        for (int i = -side; i <= side; i++) {
            if (ground.depth(i, j) > ahead * ground.ahead) continue;
            const size_t k = (size_t)(i + side);
            const Corner c[] = {line[k], line[k + 1], next[k], next[k + 1]};
            const auto all = [&](auto is) { return std::all_of(c, c + 4, is); };
            if (all([&](const Corner &p) { return p.x < -edge; }) || all([&](const Corner &p) { return p.x > 320 + edge; }) || all([&](const Corner &p) { return p.y < -over; }) ||
                all([&](const Corner &p) { return p.y > 240 + over; }) || !all([&](const Corner &p) { return p.z > ground.lens / 2 && std::abs(p.x) < 1023 && std::abs(p.y) < 1023; })) continue;
            lay(c, middle_x + i * size, middle_z + j * size);
        }
    }
}

bool water_as_it_is(void) { return psx_mod_widescreen_view_x_margin() <= 0 && !more() && !bof4_camera_turn() && !bof4_camera_tilt(); }
void name_water(uint32_t at, uint32_t end, int x, int z) { if (more()) bof4_name(at, end, 4ull << 60 | (uint64_t)(uint16_t)x << 16 | (uint16_t)z); }

/* The sea around the ship: ten by ten squares below the camera, and as many again in three of the eight directions around, those it looks at. */
constexpr uint32_t kSea = us(0x801F2C78), kSeaIs[] = {code(0x801F2C78, 0, 0x27BDFFC0), code(0x801F2C78, 1, 0xAFB20030), code(0x801F2C78, 2, 0x00809021), code(0x801F2C78, 3, 0xAFB1002C)};         /* (how far aside, how far the water has run) */
constexpr uint32_t kSine = us(0x801F33B8), kWaves = kScratch + 0x200, kTime = us(0x80116B20), kSetMode = us(0x8016EA14), kPushView = us(0x80169824), kPopView = us(0x801698C8), kSetView = us(0x80142FFC);

int sea(CPUState *cpu) {
    constexpr int kSize = 0x200, kAhead = 13;
    if (water_as_it_is()) return 0;
    if (half(cpu->gpr[4]) || half(cpu->gpr[4] + 4)) return 1;          /* the squares beside: they are here already */
    if (!s_backdrop.empty() && psx_mod_read_word(kPacket) <= s_backdrop.back()) s_backdrop.clear();
    const size_t before = s_backdrop.size();
    const uint32_t run = 0x3F - (cpu->gpr[5] * 2 & 0x3F), back = cpu->gpr[31], sp = cpu->gpr[29];
    const auto call = [&](uint32_t what, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0) { psx_mod_call_guest(cpu, what, back, a, b, c, d); };
    const auto repeat = [&](uint32_t dots) {               /* the part of the texture that is shown again and again */
        psx_mod_write_word(sp - 0x20, 0);
        psx_mod_write_word(sp - 0x1C, dots << 16 | dots);
        psx_mod_write_word(sp - 0x30, sp - 0x20);          /* the fifth argument */
        call(kSetMode, psx_mod_read_word(kPacket), 0, 1, 0);
        call(kAddPiece, kBackdrop, 12);
    };
    cpu->gpr[29] = sp - 0x40;
    call(kSine);
    repeat(0x40);
    call(kPushView);
    for (int i = 0; i < 8; i += 4) psx_mod_write_word(kCamera + 0x3C + i, psx_mod_read_word(kCamera + 0xC + i));
    call(kSetView);
    const int time = psx_mod_read_half(kTime) << 5;
    const auto middle = [](uint32_t at) { return (int16_t)(half(at) & 0xFC00) / 2 - 0x40; };
    squares(Ground(cpu), kSize, middle(kCamera + 0x3C), middle(kCamera + 0x40), widened(kAhead) + 1, kAhead,
        [&](int x, int z) { return (int8_t)psx_mod_read_byte(kWaves + ((((x + (z >> 1)) * 2 + time) >> 4) & 0xFF)); },
        [&](const Corner *c, int x, int z) {
            const uint32_t at = psx_mod_read_word(kPacket);
            if (at + 40 + 0x100 > bof4_room_end()) return;
            constexpr uint32_t from[] = {0x3D800000, 0x001D0040, 0x4000, 0x4040};
            psx_mod_write_word(at, 9u << 24);
            psx_mod_write_word(at + 4, 0x2C808080);
            for (uint32_t k = 0; k < 4; k++) write_corner(at + 8 + 8 * k, c[k]), psx_mod_write_word(at + 12 + 8 * k, from[k] + (run << 8));
            call(kAddPiece, kBackdrop, 40);
            name_water(at, at + 40, x >> 9, z >> 9);
        });
    repeat(0x100);
    call(kPopView);
    cpu->gpr[29] = sp;
    s_backdrop.resize(std::min(before, s_backdrop.size()));            /* nothing here needs to be made wider */
    return 1;
}

/* The poisoned water at the fishing spot of Chamba, which glimmers: each corner has a light of its own. */
constexpr uint32_t kPoison = us(0x801F0DD4), kPoisonIs[] = {code(0x801F0DD4, 0, 0x27BDFFF0), code(0x801F0DD4, 1, 0x3C048014), code(0x801F0DD4, 2, 0x24848168), code(0x801F0DD4, 3, 0xAFB00008)}, kGlimmer = us(0x801F19A4), kLists = us(0x80116B18);

int poison(CPUState *cpu) {
    constexpr int kSize = 0x100;
    if (water_as_it_is()) return 0;
    const auto middle = [](uint32_t at, uint32_t aside) { return (((half(at) >> 1) + half(aside)) & -kSize) - 0x40; };
    const int time = (int)psx_mod_read_word(kTime), side = widened(half(kCamera + 0x7E)) + half(kCamera + 0x7C) + 1;
    const auto wave = [](int i) { return half(kGlimmer + 2 * (uint32_t)(i & 0x7F)); };
    const auto light = [&](int x, int z) {
        const int a = std::min(wave((x >> 4) + (wave(z >> 3) >> 7) + (time >> 1)) + 0x1000, 0x1FFF), b = std::min(wave((z >> 4) + (wave(x >> 3) >> 7) + time) + 0x1000, 0x1FFF);
        return (uint32_t)(((a >> 6) + (b >> 6)) >> 1 & 0xFF) * 0x010101u;
    };
    const uint32_t list = psx_mod_read_word(kLists) + 0x888;
    squares(Ground(cpu), kSize, middle(kCamera + 0x3C, kCamera + 0x98), middle(kCamera + 0x40, kCamera + 0x9A), side, side, [](int, int) { return 0; },
        [&](const Corner *c, int x, int z) {
            const uint32_t at = psx_mod_read_word(kPacket);
            if (x < -0x40 || at + 52 + 0x100 > bof4_room_end()) return;        /* there the land begins */
            constexpr uint32_t from[] = {0x3D800020, 0x00BD1F20, 0x003F, 0x1F3F};
            for (uint32_t k = 0; k < 4; k++) {
                psx_mod_write_word(at + 4 + 12 * k, (k ? 0 : 0x3E000000) | light(x + (k & 1 ? kSize : 0), z + (k & 2 ? kSize : 0)));
                write_corner(at + 8 + 12 * k, c[k]);
                psx_mod_write_word(at + 12 + 12 * k, from[k]);
            }
            psx_mod_write_word(at, 12u << 24 | (psx_mod_read_word(list) & 0xFFFFFF));
            psx_mod_write_word(list, (psx_mod_read_word(list) & 0xFF000000) | (at & 0xFFFFFF));
            psx_mod_write_word(kPacket, at + 52);
            name_water(at, at + 52, x >> 8, z >> 8);
        });
    return 1;
}

/* What is see-through and bends what lies behind it: the game copies its outline out of the picture so far, to (512, 0), and paints it with that.
 * The outline may begin left of the picture or above it. There video memory goes on at its other end, for a console; the toolkit stops
 * at the edge and copies nothing more. So only what can be seen is copied, to where it would have come. */
constexpr uint32_t kCopy = us(0x8016E8D4);                 /* (packet, rectangle, to x, to y) */

int copy(CPUState *cpu) {
    for (uint32_t axis = 0; axis < 2; axis++) {
        const uint32_t from = cpu->gpr[5] + 2 * axis;
        const int before = -half(from), size = half(from + 4);
        if (before <= 0 || size <= 0) continue;
        const int cut = std::min(before, size);
        psx_mod_write_half(from, 0);
        psx_mod_write_half(from + 4, (uint16_t)(size - cut));      /* 0: the game's code then leaves the copy out */
        cpu->gpr[6 + axis] += (uint32_t)cut;
    }
    return 0;
}

/* The creature in the crater. Beside the old picture there is nothing to paint it with, so the pieces out there are left out: what is behind shows. */
constexpr int kCrater = 0x40D, kField = 2;

void creature(uint32_t list) {
    for (int i = 0; i < 20000; ++i) {
        const uint32_t at = us(0x80000000) | (list & 0xFFFFFC), tag = psx_mod_read_word(at);
        if (tag >> 24 == 9 && (psx_mod_read_byte(at + 7) & 0xFD) == 0x2C && (psx_mod_read_half(at + 22) & 0x19F) == 0x108)
            for (uint32_t corner = 0; corner < 4; corner++)
                if (const int x = half(at + 8 + 8 * corner); x < 0 || x > 320) {
                    psx_mod_write_word(at, tag & 0xFFFFFF);
                    break;
                }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) break;
        list = tag;
    }
}

struct Register {
    Register() {
        func_override_add("bof4.picture.copy", kCopy, copy, FO_CREDIT_SELF);
        func_override_add("bof4.picture.backdrop", kAddPiece, add_piece, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.picture.rim", kRim, rim, kRimIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.picture.panorama", kPanorama, panorama, kPanoramaIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.picture.three_skies", kThreeSkies, three_skies, kThreeSkiesIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.picture.three_day_skies", kThreeDaySkies, three_skies, kThreeDaySkiesIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.picture.swirl", kSwirl, swirl, kSwirlIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.picture.sea", kSea, sea, kSeaIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.picture.poison", kPoison, poison, kPoisonIs, 4, FO_CREDIT_SELF);
        func_override_add("bof4.picture.layer", kLayer, layer, FO_CREDIT_SELF);
        func_override_add("bof4.picture.slanted", kSlanted, slanted, FO_CREDIT_SELF);
        func_override_add("bof4.picture.straight", kStraight, straight, FO_CREDIT_SELF);
        func_override_add("bof4.picture.tiles", kDrawTiles, draw_tiles, FO_CREDIT_SELF);
        func_override_add("bof4.picture.models", kModelReach, model_reach, FO_CREDIT_SELF);
    }
} s_register;

/* Pictures have a number, here and in memory where the game keeps nothing. A saved state brings its own. */
constexpr uint32_t kNumber = us(0x8001F000);
bool s_loaded;

}  // namespace

bool bof4_picture_loaded(void) { return s_loaded; }

/* A piece with four corners as wide as a very wide picture: the PlayStation's graphics chip leaves out whatever is wider than 1023 dots,
 * so it becomes two, side by side. at: its first word; packet: where it is in. */
void bof4_halves(uint32_t at, uint32_t packet) {
    const uint32_t code = psx_mod_read_byte(at + 3);
    if (code >> 5 != 1 || !(code & 8)) return;
    const uint32_t textured = code >> 2 & 1, shaded = code >> 4 & 1, step = 4 * (1 + textured + shaded);
    std::vector<uint32_t> left(shaded ? 4 * (2 + textured) : 1 + 4 * (1 + textured));
    for (uint32_t i = 0; i < left.size(); i++) left[i] = psx_mod_read_word(at + 4 * i);
    const auto place = [&](int c) { return (4 + step * c) / 4; };
    const auto x = [&](int c) { return (int)(int16_t)left[place(c)]; };
    const auto [least, most] = std::minmax({x(0), x(1), x(2), x(3)});
    if (most - least < 1024) return;
    std::vector<uint32_t> right = left;
    const bool across = std::abs(x(1) - x(0)) + std::abs(x(3) - x(2)) >= std::abs(x(2) - x(0)) + std::abs(x(3) - x(1));       /* 0 to 1 and 2 to 3, or 0 to 2 and 1 to 3 */
    const auto between = [](uint32_t a, uint32_t b, int bits, int count) {       /* each part of the word, half way */
        uint32_t word = 0;
        for (int i = 0; i < count; i++) {
            const uint32_t mask = bits == 16 ? 0xFFFF : 0xFF, p = a >> bits * i & mask, q = b >> bits * i & mask;
            word |= (bits == 16 ? (uint32_t)(((int16_t)p + (int16_t)q) >> 1) & mask : (p + q + 1) >> 1) << bits * i;
        }
        return word;
    };
    for (const auto &[a, b] : {std::pair<int, int>{0, across ? 1 : 2}, {across ? 2 : 1, 3}}) {
        const uint32_t dot = between(left[place(a)], left[place(b)], 16, 2);
        if (shaded) {
            const uint32_t colour = between(left[place(a) - 1], left[place(b) - 1], 8, 3);
            right[place(a) - 1] = (right[place(a) - 1] & 0xFF000000) | colour, left[place(b) - 1] = (left[place(b) - 1] & 0xFF000000) | colour;
        }
        if (textured) {
            const uint32_t from = between(left[place(a) + 1], left[place(b) + 1], 8, 2);
            right[place(a) + 1] = (right[place(a) + 1] & 0xFFFF0000) | from, left[place(b) + 1] = (left[place(b) + 1] & 0xFFFF0000) | from;
        }
        right[place(a)] = left[place(b)] = dot;
    }
    Room room(packet);
    if (!room.add(right)) return;
    for (uint32_t i = 0; i < left.size(); i++) psx_mod_write_word(at + 4 * i, left[i]);
}

/* The graphics chip knows no place beyond 1023 and leaves out a piece that reaches there. So such a piece ends sooner, but outside of what is seen:
 * at one of its eighths, because smooth motion knows it by the part of the painting it shows. at: its first word. */
void bof4_within_reach(uint32_t at, int margin) {
    const uint32_t code = psx_mod_read_byte(at + 3), step = code & 0x10 ? 12 : 8;
    if (code >> 5 != 1 || !(code & 8) || !(code & 4)) return;
    const auto x = [&](int c) { return half(at + 4 + step * c); };
    const auto u = [&](int c) { return (int)psx_mod_read_byte(at + 8 + step * c); };
    const int left = x(0), wide = x(1) - left, first = u(0), dots = u(1) - first;
    if ((left >= -1023 && left + wide <= 1023) || wide < 8 || std::abs(dots) < 8 || x(2) != left || x(3) != x(1) || u(2) != first || u(3) != u(1)) return;
    int from = 0, to = 8;
    while (to > 1 && left + wide * (to - 1) / 8 >= 320 + margin) to--;
    while (from < to - 1 && left + wide * (from + 1) / 8 <= -margin) from++;
    for (int c = 0; c < 4; c++) {
        const int part = c & 1 ? to : from;
        psx_mod_write_half(at + 4 + step * c, (uint16_t)(left + wide * part / 8));
        psx_mod_write_byte(at + 8 + step * c, (uint8_t)(first + dots * part / 8));
    }
}

void bof4_picture_send(uint32_t list) {
    if (++s_sent - s_drawn < 4 && (s_turning || psx_mod_read_half(kMode) == GOING)) s_drawn = s_sent - 1;      /* on the way to the next map */
    s_fight = psx_mod_read_half(kMode) == FIGHT && (s_fight || map_on_screen());
    const int margin = psx_mod_widescreen_view_x_margin();
    if (margin > 0 && psx_mod_read_half(kMode) == kField && psx_mod_read_half(kMap) == kCrater) creature(list);
    s_sky.assign(1, {});
    if (margin > 0 || more()) {
        static uint32_t number = 0;
        s_loaded = psx_mod_read_word(kNumber) != number;
        psx_mod_write_word(kNumber, ++number);
        if (s_loaded) {
            s_glow.clear();
            s_carpets.clear();
            s_backdrop.clear();
            s_panorama = s_three_skies = false;
            return;
        }
    }
    widen_glow();
    if (map_on_screen() && (margin > 0 || more())) for (const Carpet &c : s_carpets) widen_carpet(c, margin);
    s_carpets.clear();
    if (map_on_screen() && !s_backdrop.empty()) {
        std::vector<Piece> sky;
        uint32_t mode[2] = {0xE1000000, 0xE2000000}, from = 0, to = 0;         /* and the row of tiles it is in */
        const auto beside = [](uint32_t a, uint32_t b) {
            return psx_mod_read_word(a + 16) == psx_mod_read_word(b + 8) && psx_mod_read_word(a + 32) == psx_mod_read_word(b + 24);
        };
        const auto row_ends = [&] {
            if (margin > 0 && from != to) widen_row(from, to, margin);
            from = to = 0;
        };
        for (const uint32_t at : s_backdrop) {
            const uint32_t word = psx_mod_read_word(at + 4), code = word >> 24 & ~2u;      /* bit 1: see-through */
            if (code != 0x2C || (to && !beside(to, at))) row_ends();
            if (word >> 24 == 0xE1) {
                mode[0] = word;
                if (const uint32_t window = psx_mod_read_word(at + 8); window >> 24 == 0xE2) mode[1] = window;
                else if (psx_mod_read_byte(at + 3) > 1 && !window) mode[1] = 0xE2000000;
            } else if (code == 0x28 || code == 0x2C || code == 0x38 || code == 0x3C) {
                if (margin > 0 && !bof4_moon(at + 4)) widen_quad(at, code, margin);
                if (code == 0x2C) from = from ? from : at, to = at;
            } else if (code == 0x64) {
                if (s_three_skies && sky.size() == 3) {        /* the fourth */
                    psx_mod_write_word(at, psx_mod_read_word(at) & 0xFFFFFF);
                    continue;
                }
                if ((mode[0] >> 7 & 3) == 2 && std::abs((int)(mode[0] & 0xF) * 64 + psx_mod_read_byte(at + 12) - half(at + 8)) <= 16) continue;      /* no sky but the picture before: see trail() */
                sky.push_back({at, mode[0] & 0x1FF, mode[1], half(at + 8), half(at + 10), half(at + 16), half(at + 18)});
                s_after[0] = mode[0], s_after[1] = mode[1];
                s_sky[0].push_back({at, mode[0] & 0x1FF});
            }
        }
        row_ends();
        if (s_panorama && !sky.empty()) widen_panorama(sky.back().at, margin);
        else if (!sky.empty()) widen_sky(sky, margin, s_three_skies);
    }
    s_panorama = s_three_skies = false;
    s_backdrop.clear();
    if (s_fight) bof4_spells_send(list, map_on_screen());
}

const std::vector<std::vector<Bof4Sky>> &bof4_picture_sky(void) { return s_sky; }

void bof4_picture_step(void) {
    static unsigned seen = ~0u;
    static char now[8] = "4:3";
    psx_mod_set_world_scene_predicate(wide_scene);
    if (seen == bof4_options_generation) return;
    seen = bof4_options_generation;
    const char *shape = bof4_option_get("picture.shape");
    if (!std::strcmp(shape, now)) return;
    std::strncpy(now, shape, sizeof now - 1);
    if (!std::strcmp(shape, "window")) psx_mod_set_adaptive_display_aspect(48, 9);
    else if (!std::strcmp(shape, "4:3") || !std::strcmp(shape, "stretch")) psx_mod_set_fixed_display_aspect(4, 3);
    else psx_mod_set_fixed_display_aspect((uint32_t)std::atoi(shape), 9);
}
