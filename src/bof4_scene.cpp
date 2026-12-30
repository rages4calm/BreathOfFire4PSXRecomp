/* The pieces of a map (bof4_scene.h). They are read from the map file the way bof4_light.cpp does it, which was checked against the
 * game's own picture in 80 places, and here with what the light has no use for: how a tile is turned, the colour of every
 * corner, and what may be seen through. docs/FUNCTIONS.md describes the file.
 *
 * Doors, chests, cranes and people are things of their own and not among the pieces. */
#include "bof4_where.h"
#include "bof4_scene.h"
#include "gpu.h"
#include "mod_plugins.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

constexpr uint32_t kFile = us(0x8011C954), kSection = us(0x8011C946), kCamera = us(0x80138168), kLayers = kCamera + 8, kTables = kCamera + 0xE0;
constexpr double kDown = 0.64, kUp = 0.77;             /* the game looks down at 40 degrees, and so does the map; on the world map straight down */
constexpr double kDots = 0.3;                          /* a cell of the ground is 19 dots wide, about as many as its picture has */
constexpr int kMost = 6000;

uint32_t word(uint32_t at) { return psx_mod_read_word(at); }
int half(uint32_t at) { return (int16_t)psx_mod_read_half(at); }
int byte(uint32_t at) { return psx_mod_read_byte(at); }
int small(uint32_t at) { return (int8_t)psx_mod_read_byte(at); }
bool inside(uint32_t at) { return at >= 0x80010000 && at < 0x80200000; }

/* A picture out of video memory, the way its four corners lie. */
uint16_t texture(Bof4Scene &s, const uint8_t (&uv)[4][2], uint32_t clut, uint32_t page) {
    uint64_t key = 0;
    for (const auto &c : uv) key = key << 16 | (uint32_t)c[0] << 8 | c[1];
    const auto [it, fresh] = s.known.try_emplace({key, page << 16 | clut}, (uint16_t)s.textures.size());
    if (!fresh) return it->second;
    const int px = (int)(page & 15) * 64, py = (int)(page >> 4 & 1) * 256, cx = (int)(clut & 63) * 16, cy = (int)(clut >> 6 & 511), deep = (int)(page >> 7 & 3);
    Bof4Texture out;
    const auto apart = [&](int a, int b) { return std::max(std::abs(uv[a][0] - uv[b][0]), std::abs(uv[a][1] - uv[b][1])); };
    out.w = (uint8_t)std::min(255, std::max(apart(0, 1), apart(2, 3)) + 1);
    out.h = (uint8_t)std::min(255, std::max(apart(0, 2), apart(1, 3)) + 1);
    out.px.reserve((size_t)out.w * out.h);
    for (int j = 0; j < out.h; ++j)
        for (int i = 0; i < out.w; ++i) {
            const double a = out.w > 1 ? (double)i / (out.w - 1) : 0, b = out.h > 1 ? (double)j / (out.h - 1) : 0;
            const auto mix = [&](int k) { return (int)std::lround((uv[0][k] * (1 - a) + uv[1][k] * a) * (1 - b) + (uv[2][k] * (1 - a) + uv[3][k] * a) * b); };
            const int x = mix(0), y = mix(1);
            uint16_t c = gpu_vram_peek(px + (deep >= 2 ? x : deep ? x / 2 : x / 4), py + y);
            if (deep < 2) c = gpu_vram_peek(cx + (deep ? c >> (x & 1) * 8 & 255 : c >> (x & 3) * 4 & 15), cy);
            out.px.push_back(c);
        }
    s.textures.push_back(std::move(out));
    return it->second;
}

/* Which corner of a tile's picture lies at which corner of the ground: turned by bits 2 and 3 of its word, mirrored by bit 1. As 80143958 does it. */
void turned(uint32_t what, uint8_t (&uv)[4][2]) {
    constexpr int kAcross[] = {31, 15, 47, 63}, kDeep[] = {31, 15, 31, 31};
    const uint32_t size = what >> 20 & 3, turn = what >> 2 & 3;
    const uint8_t u = (uint8_t)((what >> 24 & 15) * 16), v = (uint8_t)((what >> 28) * 16), u2 = (uint8_t)(u + kAcross[size]), v2 = (uint8_t)(v + kDeep[size]);
    const bool mirror = what & 2;
    const int first = turn == 0 ? 0 : turn == 1 ? 1 : turn == 2 ? 2 : 3, last = 3 - first;
    uv[first][0] = u; uv[first][1] = v; uv[last][0] = u2; uv[last][1] = v2;
    const int a = first == 0 || first == 3 ? 1 : 0, b = 3 - a;       /* the other two */
    const int p = a == 1 ? 3 : 2, q = a == 1 ? 0 : 1;                /* the first of them takes across from p and down from q, the second the other way round */
    uv[a][0] = uv[mirror ? q : p][0]; uv[a][1] = uv[mirror ? p : q][1];
    uv[b][0] = uv[mirror ? p : q][0]; uv[b][1] = uv[mirror ? q : p][1];
}

}  // namespace

/* The layers of the map that are drawn: one for each floor of the place we are in. */
void bof4_scene_take(Bof4Scene &s) {
    const uint32_t file = word(kFile);
    if (!inside(file)) return;
    uint32_t tables[32];
    for (uint32_t i = 0; i < 32; ++i) tables[i] = word(kTables + 4 * i);
    const uint32_t first = (uint32_t)psx_mod_read_half(kSection), lists = (uint32_t)byte(file + 3);
    for (uint32_t i = first; i < first + (uint32_t)byte(kLayers) && i < lists; ++i) {
        const uint32_t list = file + word(file + 0xC4 + 4 * i), layer = file + word(file + 4 + 4u * (uint32_t)byte(list));
        if (!inside(list) || !inside(layer)) continue;
        const int off[3] = {half(kCamera + 0xA0 + 8 * i), half(kCamera + 0xA2 + 8 * i), half(kCamera + 0xA4 + 8 * i)};
        const auto put = [&](const int (&c)[4][3], const uint8_t (&uv)[4][2], uint32_t number, uint32_t light, int flags, bool ground, int away = 0) {
            if (s.textures.size() >= 0xFFFF || s.pieces.size() >= 100000) return;
            Bof4Piece p{};
            int middle[2] = {};
            for (int k = 0; k < 4; ++k) {
                p.at[k][0] = (int16_t)(c[k][0] / 2); p.at[k][1] = (int16_t)(c[k][2] / 2); p.at[k][2] = (int16_t)(c[k][1] / 2);
                p.light[k] = psx_mod_read_half(light + 2u * (uint32_t)k);
                middle[0] += p.at[k][0]; middle[1] += p.at[k][1];
            }
            const uint32_t clut = tables[number & 31] & 0xFFFF, page = tables[number & 31] >> 16;
            p.texture = texture(s, uv, clut, page);
            p.x = (uint8_t)std::clamp((middle[0] / 4 + 32) / 64, 0, 255); p.z = (uint8_t)std::clamp((middle[1] / 4 + 32) / 64, 0, 255);
            p.floor = (uint8_t)(i - first);
            p.look = (uint8_t)((flags & 0x10 ? 1 | (page >> 5 & 3) << 1 : 0) | (flags & 0x20 ? 8 : 0) | (ground ? 16 : 0));
            p.away = (uint8_t)away;
            s.pieces.push_back(p);
        };
        const uint32_t rows = layer + word(layer + 4), tiles = layer + word(layer + 8), many = layer + word(layer + 12), walls = layer + word(layer + 16);
        for (int z = 0; z < psx_mod_read_half(layer + 2) && z < 256; ++z) {
            const uint32_t row = rows + 4u * (uint32_t)z;
            const int from = byte(row), count = byte(row + 1), start = psx_mod_read_half(row + 2);
            for (int k = 0; k < count; ++k) {
                const uint32_t tile = tiles + 16u * (uint32_t)(start + k), what = word(tile);
                const int x0 = (from + k) * 256 - 64 + off[0], z0 = z * 256 - 64 + off[2];
                uint32_t walls_here = (what & 0xFFFF) >> 1, wall = walls + 32 * (what >> 16);
                if (what & 1) {
                    int c[4][3];
                    for (int q = 0; q < 4; ++q) { c[q][0] = x0 + (q & 1) * 256; c[q][1] = off[1] + small(tile + 4 + (uint32_t)q) * 16; c[q][2] = z0 + (q >> 1) * 256; }
                    uint8_t uv[4][2];
                    turned(what, uv);
                    put(c, uv, what >> 16 & 15, tile + 8, (int)(what & 0x30), true);
                    const uint32_t group = (what >> 8 & 255) | (what >> 14 & 0x300);
                    walls_here = group == 0x3FF ? 0 : psx_mod_read_half(many + 4 * group);
                    wall = group == 0x3FF ? 0 : walls + 32u * psx_mod_read_half(many + 4 * group + 2);
                }
                for (uint32_t q = 0; q < walls_here && q < 256; ++q, wall += 32) {
                    int c[4][3];
                    uint8_t uv[4][2];
                    for (uint32_t e = 0; e < 4; ++e) {
                        c[e][0] = x0 + small(wall + 4 * e) * 16; c[e][1] = off[1] + small(wall + 4 * e + 1) * 16; c[e][2] = z0 + small(wall + 4 * e + 2) * 16;
                        uv[e][0] = (uint8_t)byte(wall + 16 + 2 * e); uv[e][1] = (uint8_t)byte(wall + 17 + 2 * e);
                    }
                    put(c, uv, (uint32_t)byte(wall + 3), wall + 24, byte(wall + 7), false);
                }
            }
        }
        for (uint32_t p = 0; p < (uint32_t)byte(list + 2); ++p) {
            const uint32_t place = list + 4 + 12 * p, model = file + word(file + 0x24 + 4u * (uint32_t)byte(place));
            if (!(byte(place + 2) & 0x20) || !inside(model)) continue;        /* not there at this point of the story */
            const int turn = byte(place + 2) & 3, base[3] = {psx_mod_read_half(place + 4) * 16 - 64 + (off[0] & 255), psx_mod_read_half(place + 6) * 16 + off[1], psx_mod_read_half(place + 8) * 16 - 64 + (off[2] & 255)};
            const uint32_t faces = psx_mod_read_half(model), sets = file + word(file + 0x128), light = sets + psx_mod_read_half(sets + 4 + 2u * (uint32_t)byte(place + 1));
            for (uint32_t q = 0; q < faces && q < 1024; ++q) {
                const uint32_t face = model + 8 + 24 * q;
                int c[4][3];
                uint8_t uv[4][2];
                for (uint32_t e = 0; e < 4; ++e) {
                    const int x = small(face + 4 * e) * 16, z = small(face + 4 * e + 2) * 16;
                    c[e][0] = base[0] + (turn == 0 ? x : turn == 1 ? z : turn == 2 ? -x : -z);
                    c[e][1] = base[1] + small(face + 4 * e + 1) * 16;
                    c[e][2] = base[2] + (turn == 0 ? z : turn == 1 ? -x : turn == 2 ? -z : x);
                    uv[e][0] = (uint8_t)byte(face + 16 + 2 * e); uv[e][1] = (uint8_t)byte(face + 17 + 2 * e);
                }
                put(c, uv, (uint32_t)byte(face + 3), light + 8 * q, byte(face + 7), false, byte(place + 2) & 4 ? byte(place + 11) : 0);
            }
        }
    }
}

int Bof4Scene::height(double x, double z, int floor) const {
    const double px = x * 64, pz = z * 64;
    int best = 1 << 20, up = 0;
    for (const Bof4Piece &p : pieces) {
        if (!(p.look & 16) || (floor >= 0 && p.floor != floor) || p.floor >= best) continue;
        const double a = (px - p.at[0][0]) / std::max(1, p.at[1][0] - p.at[0][0]), b = (pz - p.at[0][1]) / std::max(1, p.at[2][1] - p.at[0][1]);
        if (a < 0 || b < 0 || a > 1 || b > 1) continue;
        best = p.floor;
        up = (int)std::lround((p.at[0][2] * (1 - a) + p.at[1][2] * a) * (1 - b) + (p.at[2][2] * (1 - a) + p.at[3][2] * a) * b);
    }
    return best == 1 << 20 && floor >= 0 ? height(x, z, -1) : up;
}

/* --- the game's camera ---------------------------------------------------------------------------------------------- */
Bof4Look bof4_scene_look() {
    Bof4Look l{};
    for (uint32_t i = 0; i < 9; ++i) l.m[i / 3][i % 3] = half(kCamera + 0x54 + 2 * i) / 4096.0;
    for (uint32_t i = 0; i < 3; ++i) { l.move[i] = (int32_t)word(kCamera + 0x2C + 4 * i); l.at[i] = half(kCamera + 0x3C + 2 * i) >> 1; }
    l.width = (int32_t)word(kCamera + 0x1C);
    l.good = l.width >= 1 && std::hypot(l.m[0][0], l.m[0][2]) > 0.1;
    return l;
}
bool bof4_scene_sees(const Bof4Look &l, const Bof4Piece &p) {
    double c[3] = {}, seen[3];
    for (const auto &a : p.at) { c[0] += a[0] / 2.0; c[1] += a[2] / 2.0; c[2] += a[1] / 2.0; }        /* the middle, in the game's own units */
    for (int i = 0; i < 3; ++i) seen[i] = l.m[i][0] * (c[0] - l.at[0]) + l.m[i][1] * (c[1] - l.at[1]) + l.m[i][2] * (c[2] - l.at[2]) + l.move[i];
    return seen[2] > 1 && std::abs(seen[0] / seen[2] * l.width) < 168 && std::abs(seen[1] / seen[2] * l.width) < 128;
}
int bof4_scene_turn(const Bof4Look &l) { return (int)std::lround(std::atan2(l.m[0][2], l.m[0][0]) * 2048 / 3.14159265) & 4095; }

/* --- the drawing ---------------------------------------------------------------------------------------------------- */
void Bof4Picture::place(double x, double z, double up, int *to_x, int *to_y) const {
    const double px = x * 64, pz = z * 64;
    *to_x = (int)std::lround((px * side + pz * front) * scale) - left;
    *to_y = (int)std::lround(((pz * side - px * front) * down - up * rise) * scale) - top;
}

/* From far above, so that nothing gets smaller with distance: a map can be laid side by side with what one sees. What the game leaves
 * out because it shows its back is left out here too; without that no room could be looked into. */
Bof4Picture bof4_scene_draw(const Bof4Scene &scene, int turn, bool flat) {
    Bof4Picture out;
    out.down = flat ? 1 : kDown; out.rise = flat ? 0 : kUp;
    const int from = ((turn + 0x100) & 0xFFF) >> 9;     /* one of eight sides; some things in front of a room are not shown from there (80149EE0) */
    out.side = std::cos(turn * 3.14159265 / 2048); out.front = std::sin(turn * 3.14159265 / 2048); out.scale = kDots;
    struct Flat { double x[4], y[4], far[4]; const Bof4Piece *p; };
    std::vector<Flat> all, through;
    double left = 1e9, right = -1e9, top = 1e9, low = -1e9;
    for (const Bof4Piece &p : scene.pieces) {
        if (p.away >> from & 1) continue;
        Flat f{{}, {}, {}, &p};
        for (int i = 0; i < 4; ++i) {
            /* `ahead` grows away from who looks */
            const double ahead = p.at[i][0] * out.front - p.at[i][1] * out.side;
            f.x[i] = (p.at[i][0] * out.side + p.at[i][1] * out.front) * out.scale;
            f.y[i] = (-ahead * out.down - p.at[i][2] * out.rise) * out.scale;
            f.far[i] = ahead * out.rise - p.at[i][2] * out.down;
        }
        const auto side = [&](int a, int b, int c) { return (f.x[b] - f.x[a]) * (f.y[c] - f.y[a]) - (f.x[c] - f.x[a]) * (f.y[b] - f.y[a]); };
        if (side(0, 1, 2) <= 0 && side(1, 2, 3) >= 0) continue;
        for (int i = 0; i < 4; ++i) { left = std::min(left, f.x[i]); right = std::max(right, f.x[i]); top = std::min(top, f.y[i]); low = std::max(low, f.y[i]); }
        (p.look & 1 ? through : all).push_back(f);
    }
    if (all.empty() && through.empty()) return out;
    if (const double much = std::max(right - left, low - top) / kMost; much > 1) {      /* a very large place: smaller dots */
        out.scale /= much; left /= much; right /= much; top /= much; low /= much;
        for (auto *list : {&all, &through}) for (Flat &f : *list) for (int i = 0; i < 4; ++i) { f.x[i] /= much; f.y[i] /= much; }
    }
    out.left = (int)std::floor(left) - 2; out.top = (int)std::floor(top) - 2;
    out.w = (int)std::ceil(right) + 2 - out.left; out.h = (int)std::ceil(low) + 2 - out.top;
    out.px.assign((size_t)out.w * (size_t)out.h, 0);
    std::vector<float> deep((size_t)out.w * (size_t)out.h, 1e9f);
    std::stable_sort(through.begin(), through.end(), [](const Flat &a, const Flat &b) { return a.far[0] + a.far[1] + a.far[2] + a.far[3] > b.far[0] + b.far[1] + b.far[2] + b.far[3]; });
    const auto draw = [&](const Flat &f) {
        const Bof4Texture &t = scene.textures[f.p->texture];
        const unsigned look = f.p->look;
        constexpr double kS[4] = {0, 1, 0, 1}, kT[4] = {0, 0, 1, 1};
        for (int part = 0; part < 2; ++part) {         /* two triangles, as the console draws them */
            const int a = part ? 1 : 0, b = part ? 2 : 1, c = part ? 3 : 2;
            const double ax = f.x[a] - out.left, ay = f.y[a] - out.top, bx = f.x[b] - out.left, by = f.y[b] - out.top, cx = f.x[c] - out.left, cy = f.y[c] - out.top;
            const double area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
            if (std::abs(area) < 0.01) continue;
            const int y0 = std::max(0, (int)std::floor(std::min({ay, by, cy}))), y1 = std::min(out.h - 1, (int)std::ceil(std::max({ay, by, cy})));
            const int x0 = std::max(0, (int)std::floor(std::min({ax, bx, cx}))), x1 = std::min(out.w - 1, (int)std::ceil(std::max({ax, bx, cx})));
            for (int j = y0; j <= y1; ++j)
                for (int i = x0; i <= x1; ++i) {
                    const double px = i + 0.5, py = j + 0.5;
                    const double kb = ((px - ax) * (cy - ay) - (cx - ax) * (py - ay)) / area, kc = ((bx - ax) * (py - ay) - (px - ax) * (by - ay)) / area, ka = 1 - kb - kc;
                    if (ka < -1e-6 || kb < -1e-6 || kc < -1e-6) continue;
                    const float far = (float)(ka * f.far[a] + kb * f.far[b] + kc * f.far[c]) + (look & 8 ? 1e6f : 0);
                    const size_t dot = (size_t)j * (size_t)out.w + (size_t)i;
                    if (far > deep[dot] + 1.5f) continue;                    /* lying on one another: the later one is on top */
                    const int u = std::clamp((int)((ka * kS[a] + kb * kS[b] + kc * kS[c]) * t.w), 0, t.w - 1), v = std::clamp((int)((ka * kT[a] + kb * kT[b] + kc * kT[c]) * t.h), 0, t.h - 1);
                    const uint16_t texel = t.px[(size_t)v * t.w + (size_t)u];
                    if (!texel) continue;
                    const bool mix = look & 1 && texel >> 15;
                    uint32_t &to = out.px[dot];
                    uint32_t now = 0xFF000000u;
                    for (int k = 0; k < 3; ++k) {
                        const int bit = 10 - 5 * k;
                        const double light = ka * (f.p->light[a] >> bit & 31) + kb * (f.p->light[b] >> bit & 31) + kc * (f.p->light[c] >> bit & 31);
                        int c8 = std::min(255, (int)((texel >> 5 * k & 31) * light * 255 / 31 / 16));
                        if (mix) {
                            const int was = (int)(to >> 8 * k & 255), how = look >> 1 & 3;
                            c8 = std::clamp(how == 0 ? (was + c8) / 2 : how == 1 ? was + c8 : how == 2 ? was - c8 : was + c8 / 4, 0, 255);
                        }
                        now |= (uint32_t)c8 << 8 * k;
                    }
                    to = now;
                    if (!mix) deep[dot] = std::min(deep[dot], far);
                }
        }
    };
    for (const Flat &f : all) draw(f);
    for (const Flat &f : through) draw(f);
    return out;
}
