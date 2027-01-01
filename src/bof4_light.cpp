/* Light on the maps: a sun with real shadows. Brought over from the same option of our Breath of Fire III port.
 *
 * The toolkit's picture effects know how far away each dot of the picture is. With the game's camera that gives its place on
 * the map, and there the sun either reaches it or not. What the sun sees is a second picture, taken from the sun's side:
 * the ground, the walls and the models of the map, once for each map, so walking costs nothing.
 *
 * People are flat pictures without a distance. They get that of an upright card at the place they stand on.
 *
 * Places here are in halves of the game's own units, 128 to a cell, x and y along the map, the third one up. */
#include "bof4_where.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <mutex>
#include <vector>

#include "bof4_light.h"
#include "bof4_options.h"
#include "gpu.h"
#include "host_overlay.h"
#include "mod_plugins.h"
#include "psx_sdl.h"
#if defined(PSX_SDL3)
#include <SDL3/SDL_opengl.h>
#else
#include <SDL_opengl.h>
#endif

namespace {

constexpr uint32_t kFile = us(0x8011C954), kMapNumber = us(0x8011C944), kSection = us(0x8011C946);       /* the map that is loaded */
constexpr uint32_t kCamera = us(0x80138168), kLayers = kCamera + 8, kTables = 0x1F800114;        /* the textures' colours and pages, by number */

struct Corner { float x, y, up, u, v; };
constexpr int kOpen = 256;
struct Mesh {
    std::vector<Corner> corners;                       /* triangles */
    std::vector<uint8_t> atlas;                        /* where a picture is solid */
    std::vector<uint8_t> open;                         /* trees and open sky, kOpen by kOpen */
    int side = 0;
    float to_sun[12] = {};                             /* a place on the map -> across, down and far in the sun's picture, 0 to 1 */
};
std::mutex s_lock;
Mesh s_mesh;
constexpr int kWho = 25;                               /* so many people and other upright pictures the light knows of: the toolkit has room for 32 values, 7 are taken */
unsigned s_made = 0;                                   /* counts the meshes */
bool s_drawn;                                          /* there is a map in this picture */
uint16_t s_tables[64][2];

struct Vec { double x, y, z; };
double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Vec unit(Vec a) { const double l = std::sqrt(dot(a, a)); return {a.x / l, a.y / l, a.z / l}; }

uint32_t word(uint32_t at) { return psx_mod_read_word(at); }
int half(uint32_t at) { return (int16_t)psx_mod_read_half(at); }
int byte(uint32_t at) { return psx_mod_read_byte(at); }
int small(uint32_t at) { return (int8_t)psx_mod_read_byte(at); }

/* --- the camera ----------------------------------------------------------------------------------------------------------- */
struct Camera {
    double turn[3][3], back[3][3], move[3], at[3];     /* seen = turn * (place - at) + move; back: the other way */
    double middle[2], width;
    bool good = false;
} s_camera;

void read_camera(Camera &c) {
    c.good = false;
    double (&m)[3][3] = c.turn;
    for (int i = 0; i < 9; ++i) m[i / 3][i % 3] = half(kCamera + 0x54 + 2u * (uint32_t)i) / 4096.0;
    for (uint32_t i = 0; i < 3; ++i) { c.move[i] = (int32_t)word(kCamera + 0x2C + 4 * i); c.at[i] = half(kCamera + 0x3C + 2 * i) >> 1; }
    c.middle[0] = 160; c.middle[1] = 120; c.width = (int32_t)word(kCamera + 0x1C);
    const Vec a{m[0][0], m[0][1], m[0][2]}, b{m[1][0], m[1][1], m[1][2]}, d{m[2][0], m[2][1], m[2][2]};
    const double whole = dot(a, cross(b, d));
    if (std::abs(whole) < 1e-6 || c.width < 1) return;
    const Vec x = cross(b, d), y = cross(d, a), z = cross(a, b);
    const double back[3][3] = {{x.x / whole, y.x / whole, z.x / whole}, {x.y / whole, y.y / whole, z.y / whole}, {x.z / whole, y.z / whole, z.z / whole}};
    std::memcpy(c.back, back, sizeof back);
    c.good = true;
}

/* the game's place -> ours */
constexpr uint32_t kOrder[3] = {0, 2, 1};
constexpr double kShift[3] = {-32, -32, 0};

/* --- when --------------------------------------------------------------------------------------------------------------- */

/* Where the light goes: over the map to the right of the game's first view and a little towards it, and down. */
Vec sun() {
    static const char *asked = std::getenv("BOF4_SUN");
    static Vec last{0.4, -0.4, -0.8};
    static uint32_t place = ~0u;
    if (const uint32_t now = psx_mod_read_half(kMapNumber); now != place && s_camera.good) {       /* turning the camera does not turn the sun */
        place = now;
        double side = 0.966, towards = 0.259, low = 56;
        if (asked) { double turn = 15; std::sscanf(asked, "%lf,%lf", &turn, &low); side = std::cos(turn * 3.14159265 / 180); towards = std::sin(turn * 3.14159265 / 180); }
        const double (&m)[3][3] = s_camera.turn, r = std::hypot(m[0][0], m[0][2]), f = std::hypot(m[2][0], m[2][2]);
        low *= 3.14159265 / 180;
        if (r > 0.1 && f > 0.1) {
            const double x = side * m[0][0] / r - towards * m[2][0] / f, y = side * m[0][2] / r - towards * m[2][2] / f, l = std::hypot(x, y);
            last = {x / l * std::cos(low), y / l * std::cos(low), -std::sin(low)};
        }
    }
    return last;
}

/* --- the map ------------------------------------------------------------------------------------------------------------- */
struct Texture { int w = 0, h = 0; bool holes = false; uint32_t colours = 0; std::vector<uint8_t> solid; };
struct Piece { double at[4][3]; uint16_t texture; int x, y; bool ground, model; };
struct Scene {
    std::vector<Piece> pieces;
    std::vector<Texture> textures;
    std::map<std::pair<uint64_t, uint32_t>, uint16_t> known;
};

uint16_t texture(Scene &s, const uint8_t (&uv)[4][2], uint32_t table) {
    const uint32_t clut = s_tables[table & 63][0], page = s_tables[table & 63][1];
    uint64_t key = 0;
    for (const auto &c : uv) key = key << 16 | (uint32_t)c[0] << 8 | c[1];
    const auto [it, fresh] = s.known.try_emplace({key, page << 16 | clut}, (uint16_t)s.textures.size());
    if (!fresh) return it->second;
    const int px = (int)(page & 15) * 64, py = (int)(page >> 4 & 1) * 256, cx = (int)(clut & 63) * 16, cy = (int)(clut >> 6 & 511), deep = (int)(page >> 7 & 3);
    Texture out;
    const auto apart = [&](int a, int b) { return std::max(std::abs(uv[a][0] - uv[b][0]), std::abs(uv[a][1] - uv[b][1])); };
    out.w = std::max(apart(0, 1), apart(2, 3)) + 1;
    out.h = std::max(apart(0, 2), apart(1, 3)) + 1;
    out.solid.reserve((size_t)out.w * (size_t)out.h);
    for (int j = 0; j < out.h; ++j)
        for (int i = 0; i < out.w; ++i) {
            const double a = out.w > 1 ? (double)i / (out.w - 1) : 0, b = out.h > 1 ? (double)j / (out.h - 1) : 0;
            const auto mix = [&](int k) { return (int)std::lround((uv[0][k] * (1 - a) + uv[1][k] * a) * (1 - b) + (uv[2][k] * (1 - a) + uv[3][k] * a) * b); };
            const int x = mix(0), y = mix(1);
            uint16_t c = gpu_vram_peek(px + (deep >= 2 ? x : deep ? x / 2 : x / 4), py + y);
            if (deep < 2) c = gpu_vram_peek(cx + (deep ? c >> (x & 1) * 8 & 255 : c >> (x & 3) * 4 & 15), cy);
            out.solid.push_back(c ? 255 : 0);
        }
    out.holes = std::count(out.solid.begin(), out.solid.end(), 0) * 50 > (long)out.solid.size();
    out.colours = page << 16 | clut;
    s.textures.push_back(std::move(out));
    return it->second;
}

bool inside(uint32_t at) { return at >= 0x80010000 && at < 0x80200000; }

/* The layers of the map that are drawn: one for each part of the place we are in. A layer has rows of tiles; a tile has ground, and
 * a number of walls or whatever stands on it. Then come the models: rocks, trees, roofs. */
void take(Scene &s, int &wide, int &high) {
    const uint32_t file = word(kFile);
    if (!inside(file)) return;
    const uint32_t first = psx_mod_read_half(kSection), lists = (uint32_t)byte(file + 3);
    for (uint32_t i = first; i < first + (uint32_t)byte(kLayers) && i < lists; ++i) {
        const uint32_t list = file + word(file + 0xC4 + 4 * i), layer = file + word(file + 4 + 4u * (uint32_t)byte(list));
        if (!inside(list) || !inside(layer)) continue;
        const int off[3] = {half(kCamera + 0xA0 + 8 * i), half(kCamera + 0xA2 + 8 * i), half(kCamera + 0xA4 + 8 * i)};
        const auto put = [&](const int (&c)[4][3], uint16_t number, bool ground, bool model = false) {
            Piece p{};
            for (int k = 0; k < 4; ++k) for (int n = 0; n < 3; ++n) p.at[k][n] = c[k][kOrder[n]] / 2.0 + kShift[n];
            p.texture = number;
            p.ground = ground;
            p.model = model;
            p.x = (int)std::floor((p.at[0][0] + p.at[1][0] + p.at[2][0] + p.at[3][0]) / 512 + 0.5);
            p.y = (int)std::floor((p.at[0][1] + p.at[1][1] + p.at[2][1] + p.at[3][1]) / 512 + 0.5);
            if (ground) wide = std::max(wide, p.x + 1), high = std::max(high, p.y + 1);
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
                    constexpr int kAcross[] = {31, 15, 47, 63}, kDown[] = {31, 15, 31, 31};
                    const int size = (int)(what >> 20 & 3), u = (int)(what >> 24 & 15) * 16, v = (int)(what >> 28) * 16;
                    const uint8_t uv[4][2] = {{(uint8_t)u, (uint8_t)v}, {(uint8_t)(u + kAcross[size]), (uint8_t)v}, {(uint8_t)u, (uint8_t)(v + kDown[size])}, {(uint8_t)(u + kAcross[size]), (uint8_t)(v + kDown[size])}};
                    if (!(what & 0x10)) put(c, texture(s, uv, what >> 16 & 15), true);        /* see-through ones, water for example, throw no shadow */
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
                    if (!(byte(wall + 7) & 0x10)) put(c, texture(s, uv, (uint32_t)byte(wall + 3)), false);
                }
            }
        }
        for (uint32_t p = 0; p < (uint32_t)byte(list + 2); ++p) {
            const uint32_t place = list + 4 + 12 * p, model = file + word(file + 0x24 + 4u * (uint32_t)byte(place));
            if (!(byte(place + 2) & 0x20) || !inside(model)) continue;        /* not there at this point of the story */
            const int turn = byte(place + 2) & 3, base[3] = {psx_mod_read_half(place + 4) * 16 - 64 + (off[0] & 255), psx_mod_read_half(place + 6) * 16 + off[1], psx_mod_read_half(place + 8) * 16 - 64 + (off[2] & 255)};
            for (uint32_t q = 0; q < psx_mod_read_half(model) && q < 1024; ++q) {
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
                if (!(byte(face + 7) & 0x10)) put(c, texture(s, uv, (uint32_t)byte(face + 3)), false, true);
            }
        }
    }
}

/* Two bytes for every cell. First: from what height on there are treetops (odd) or roofs (even), where no grass grows, in steps
 * of 16; 0: nowhere. Second: 255 under the open sky. A treetop is a pile of flat pictures with holes between the leaves, no lawn is. */
std::vector<uint8_t> open_air(const Scene &scene) {
    std::vector<uint8_t> out((size_t)kOpen * kOpen * 2, 0);
    if (!bof4_open_air(psx_mod_read_half(kMapNumber), psx_mod_read_half(kSection))) return out;
    struct Flat { int high; uint32_t colours; bool holes, top, narrow; };
    std::vector<std::vector<Flat>> cells((size_t)kOpen * kOpen);
    for (const Piece &p : scene.pieces) {
        for (int v = std::max(0, p.y - 2); v <= std::min(kOpen - 1, p.y + 2); ++v) for (int u = std::max(0, p.x - 2); u <= std::min(kOpen - 1, p.x + 2); ++u) out[2 * ((size_t)v * kOpen + (size_t)u) + 1] = 255;
        double low[3], up[3];
        for (int n = 0; n < 3; ++n) { low[n] = std::min({p.at[0][n], p.at[1][n], p.at[2][n], p.at[3][n]}); up[n] = std::max({p.at[0][n], p.at[1][n], p.at[2][n], p.at[3][n]}); }
        if (up[2] - low[2] > 24 || up[0] - low[0] < 16 || up[1] - low[1] < 16) continue;       /* not lying flat */
        const Texture &t = scene.textures[p.texture];
        for (int v = std::max(0, (int)std::floor((low[1] + 72) / 128)); v <= std::min(kOpen - 1, (int)std::floor((up[1] + 56) / 128)); ++v)
            for (int u = std::max(0, (int)std::floor((low[0] + 72) / 128)); u <= std::min(kOpen - 1, (int)std::floor((up[0] + 56) / 128)); ++u)
                cells[(size_t)v * kOpen + (size_t)u].push_back({(int)low[2], t.colours, t.holes, false, p.model && std::min(up[0] - low[0], up[1] - low[1]) <= 80});
    }
    std::vector<size_t> next;
    for (size_t i = 0; i < cells.size(); ++i) {
        std::vector<Flat> &c = cells[i];
        for (Flat &a : c)
            for (const Flat &b : c) if (a.holes && b.holes && std::abs(a.high - b.high) >= 16 && std::abs(a.high - b.high) <= 72) a.top = true;
        if (std::any_of(c.begin(), c.end(), [](const Flat &f) { return f.top; })) next.push_back(i);
    }
    /* the middle of a crown has no holes: it goes on at the same height with the same colours */
    while (!next.empty()) {
        const size_t i = next.back();
        next.pop_back();
        for (const size_t n : {i - 1, i + 1, i - kOpen, i + kOpen}) {
            if (n >= cells.size()) continue;
            bool more = false;
            for (Flat &b : cells[n]) if (!b.top) for (const Flat &a : cells[i]) if (a.top && a.high == b.high && a.colours == b.colours) { b.top = more = true; break; }
            if (more) next.push_back(n);
        }
    }
    const uint32_t map = psx_mod_read_half(kMapNumber);
    const bool bare = map == 0x100B || map == 0x1010 || map == 0x1018 || map == 0x1023;        /* green stone and tiles, nothing grows there */
    for (size_t i = 0; i < cells.size(); ++i) {
        int leaves = 1 << 20, roof = 1 << 20, ground = 1 << 20;
        for (const Flat &f : cells[i]) { if (f.top) leaves = std::min(leaves, f.high); else if (!f.holes) ground = std::min(ground, f.high); }
        for (const Flat &f : cells[i]) if (!f.top && !f.holes && f.high > ground + (f.narrow ? 32 : 200)) roof = std::min(roof, f.high);      /* a roof, the ridge of a tent */
        const int from = std::min(leaves, roof);
        out[2 * i] = (uint8_t)(bare ? 2 : from == 1 << 20 ? 0 : 2 * std::clamp(from / 16 + 32, 1, 127) + (leaves <= roof));
    }
    return out;
}

Mesh make() {
    Scene scene;
    int w = 0, h = 0;
    take(scene, w, h);
    Mesh m;
    if (scene.pieces.empty()) return m;
    /* all pictures side by side on one sheet, the tall ones first */
    struct Spot { int x, y; };
    std::vector<Spot> spot(scene.textures.size());
    std::vector<size_t> order(scene.textures.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return scene.textures[a].h > scene.textures[b].h; });
    for (m.side = 512; m.side <= 4096; m.side *= 2) {
        int x = 0, y = 0, row = 0;
        bool fits = true;
        for (size_t i : order) {
            const Texture &t = scene.textures[i];
            if (x + t.w > m.side) { x = 0; y += row; row = 0; }
            if (y + t.h > m.side) { fits = false; break; }
            spot[i] = {x, y};
            x += t.w; row = std::max(row, t.h);
        }
        if (fits) break;
    }
    if (m.side > 4096) return {};
    m.atlas.assign((size_t)m.side * (size_t)m.side, 0);
    for (size_t i = 0; i < spot.size(); ++i)
        for (int y = 0; y < scene.textures[i].h; ++y)
            std::memcpy(&m.atlas[(size_t)(spot[i].y + y) * (size_t)m.side + (size_t)spot[i].x], &scene.textures[i].solid[(size_t)y * (size_t)scene.textures[i].w], (size_t)scene.textures[i].w);

    const Vec f = unit(sun()), right = unit(cross(f, {0, 0, 1})), down = cross(f, right);
    for (const Piece &p : scene.pieces) {
        const Texture &t = scene.textures[p.texture];
        Corner c[4];
        for (int i = 0; i < 4; ++i)
            c[i] = {(float)p.at[i][0], (float)p.at[i][1], (float)p.at[i][2], ((float)spot[p.texture].x + (float)(i & 1) * (float)t.w) / (float)m.side, ((float)spot[p.texture].y + (float)(i >> 1) * (float)t.h) / (float)m.side};
        for (int i : {0, 1, 2, 1, 3, 2}) m.corners.push_back(c[i]);
    }
    m.open = open_air(scene);
    double low[3] = {1e9, 1e9, 1e9}, up[3] = {-1e9, -1e9, -1e9};
    const Vec axes[3] = {right, down, f};
    for (const Corner &c : m.corners)
        for (int i = 0; i < 3; ++i) { const double v = dot(axes[i], {c.x, c.y, c.up}); low[i] = std::min(low[i], v); up[i] = std::max(up[i], v); }
    for (int i = 0; i < 3; ++i) {
        const double by = 1 / (up[i] - low[i] + 64), from = low[i] - 32;
        m.to_sun[4 * i] = (float)(axes[i].x * by); m.to_sun[4 * i + 1] = (float)(axes[i].y * by); m.to_sun[4 * i + 2] = (float)(axes[i].z * by); m.to_sun[4 * i + 3] = (float)(-from * by);
    }
    if (std::getenv("BOF4_LIGHT_LOG")) { std::printf("light: map %04x section %d: %zu pieces, %zu textures, sheet %d, open %d\n", psx_mod_read_half(kMapNumber), psx_mod_read_half(kSection), scene.pieces.size(), scene.textures.size(), m.side, bof4_open_air(psx_mod_read_half(kMapNumber), psx_mod_read_half(kSection))); std::fflush(stdout); }
    return m;
}

#ifndef __ANDROID__                                    /* the option is not on phones */
/* ---- the sun's picture, on the thread that shows the frames ---- */
#define GL_FUNCTIONS(X) \
    X(PFNGLCREATESHADERPROC, glCreateShader) X(PFNGLSHADERSOURCEPROC, glShaderSource) X(PFNGLCOMPILESHADERPROC, glCompileShader) \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram) X(PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLLINKPROGRAMPROC, glLinkProgram) \
    X(PFNGLUSEPROGRAMPROC, glUseProgram) X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) \
    X(PFNGLGENBUFFERSPROC, glGenBuffers) X(PFNGLBINDBUFFERPROC, glBindBuffer) X(PFNGLBUFFERDATAPROC, glBufferData) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) X(PFNGLUNIFORM4FVPROC, glUniform4fv) \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
    X(PFNGLACTIVETEXTUREPROC, glActiveTexture) X(PFNGLDRAWBUFFERSPROC, glDrawBuffers)
#define DECLARE(type, name) type p_##name = nullptr;
GL_FUNCTIONS(DECLARE)

struct Gl { GLuint program = 0, vao = 0, buffer = 0, frame = 0, depth = 0, atlas = 0, open = 0, who = 0; GLint to_sun = -1; unsigned drawn = 0, context = 0; bool failed = false; int side = 4096; } s_gl;

void prepare() {
    bool ok = true;
#define LOAD(type, name) p_##name = (type)SDL_GL_GetProcAddress(#name); ok = ok && p_##name;
    GL_FUNCTIONS(LOAD)
    if (!ok) { s_gl.failed = true; return; }
    const char *vertex = "#version 330 core\nlayout(location=0) in vec3 p; layout(location=1) in vec2 t; out vec2 uv; uniform vec4 s[3];\n"
                         "void main(){vec4 w=vec4(p,1.0);uv=t;gl_Position=vec4(vec3(dot(s[0],w),dot(s[1],w),dot(s[2],w))*2.0-1.0,1.0);}";
    const char *fragment = "#version 330 core\nin vec2 uv; uniform sampler2D a; void main(){if(texture(a,uv).r<0.5)discard;}";
    s_gl.program = p_glCreateProgram();
    for (int i = 0; i < 2; ++i) {
        const GLuint s = p_glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
        p_glShaderSource(s, 1, i ? &fragment : &vertex, nullptr); p_glCompileShader(s); p_glAttachShader(s_gl.program, s);
    }
    p_glLinkProgram(s_gl.program);
    s_gl.to_sun = p_glGetUniformLocation(s_gl.program, "s");
    p_glGenVertexArrays(1, &s_gl.vao); p_glGenBuffers(1, &s_gl.buffer); p_glGenFramebuffers(1, &s_gl.frame);
    glGenTextures(1, &s_gl.depth); glGenTextures(1, &s_gl.atlas); glGenTextures(1, &s_gl.open); glGenTextures(1, &s_gl.who);
}

void draw_sun(const Mesh &m) {
    glBindTexture(GL_TEXTURE_2D, s_gl.atlas);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); p_glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, m.side, m.side, 0, GL_RED, GL_UNSIGNED_BYTE, m.atlas.data());
    glBindTexture(GL_TEXTURE_2D, s_gl.open);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG8, kOpen, kOpen, 0, GL_RG, GL_UNSIGNED_BYTE, m.open.data());
    for (const GLenum way : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, way, GL_LINEAR);
    for (const GLenum way : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, way, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, s_gl.atlas);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    p_glBindVertexArray(s_gl.vao); p_glBindBuffer(GL_ARRAY_BUFFER, s_gl.buffer);
    p_glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m.corners.size() * sizeof(Corner)), m.corners.data(), GL_STATIC_DRAW);
    p_glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Corner), nullptr); p_glEnableVertexAttribArray(0);
    p_glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Corner), (void *)12); p_glEnableVertexAttribArray(1);
    if (!s_gl.drawn) {
        glBindTexture(GL_TEXTURE_2D, s_gl.depth);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, s_gl.side, s_gl.side, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, s_gl.atlas);
    }
    p_glBindFramebuffer(GL_FRAMEBUFFER, s_gl.frame);
    p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, s_gl.depth, 0);
    const GLenum none = GL_NONE;
    p_glDrawBuffers(1, &none);
    glViewport(0, 0, s_gl.side, s_gl.side);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDepthFunc(GL_LEQUAL); glClearDepth(1); glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.5f, 4.0f);
    p_glUseProgram(s_gl.program);
    p_glUniform4fv(s_gl.to_sun, 3, m.to_sun);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)m.corners.size());
    glDisable(GL_POLYGON_OFFSET_FILL);
}

/* Everybody in the picture that is being shown, one dot each: how many there are, then where they stand and how wide they are. */
unsigned who_picture() {
    float dots[kWho + 1][4] = {};
    int there = 0;
    for (int i = 0; i < kWho; ++i) {
        const char name[] = {'u', '_', 'w', 'h', 'o', (char)('a' + i), 0};
        float one[4];
        if (psx_host_get_post_uniform(name, one) && one[3] != 0) std::copy(one, one + 4, dots[++there]);
    }
    dots[0][0] = (float)there;
    p_glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s_gl.who);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); p_glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, kWho + 1, 1, 0, GL_RGBA, GL_FLOAT, dots);
    for (const GLenum way : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, way, GL_NEAREST);
    return s_gl.who;
}

unsigned sun_picture(const char *name, int, int, void *) {
    const bool open = !std::strcmp(name, "open"), who = !std::strcmp(name, "who");
    if ((!open && !who && std::strcmp(name, "sun")) || s_gl.failed) return 0;
    if (const unsigned now = psx_host_gl_context_number(); now != s_gl.context) { s_gl = {}; s_gl.context = now; }
    std::lock_guard<std::mutex> hold(s_lock);
    if (s_mesh.corners.empty()) return 0;
    if (!s_gl.program) prepare();
    if (s_gl.failed) return 0;
    if (who) return who_picture();
    if (s_gl.drawn != s_made) {
        p_glActiveTexture(GL_TEXTURE0);
        for (const GLenum cap : {GL_BLEND, GL_CULL_FACE, GL_SCISSOR_TEST, GL_STENCIL_TEST}) glDisable(cap);
        draw_sun(s_mesh);
        s_gl.drawn = s_made;
    }
    return open ? s_gl.open : s_gl.depth;
}
#else
unsigned sun_picture(const char *, int, int, void *) { return 0; }
#endif

/* --- this picture ---------------------------------------------------------------------------------------------------------- */
void tell_camera() {
    const char *names[3] = {"u_place0", "u_place1", "u_place2"};
    for (int i = 0; i < 3; ++i) {
        const double (&r)[3] = s_camera.back[kOrder[i]];
        psx_host_set_picture_uniform(names[i], (float)(r[0] / 2), (float)(r[1] / 2), (float)(r[2] / 2),
                                     (float)((s_camera.at[kOrder[i]] - r[0] * s_camera.move[0] - r[1] * s_camera.move[1] - r[2] * s_camera.move[2]) / 2 + kShift[i]));
    }
}

/* Changes when the map does: another place (or one of its parts moves), or the story puts something else there. */
uint32_t about_map(uint32_t &things) {
    const uint32_t file = word(kFile);
    uint32_t h = (uint32_t)psx_mod_read_half(kMapNumber) << 16 | psx_mod_read_half(kSection);
    things = 0;
    if (!inside(file)) return h;
    const uint32_t first = psx_mod_read_half(kSection), lists = (uint32_t)byte(file + 3);
    h = h * 31 + (uint32_t)byte(kLayers);
    for (uint32_t i = first; i < first + (uint32_t)byte(kLayers) && i < lists; ++i) {
        const uint32_t list = file + word(file + 0xC4 + 4 * i);
        if (!inside(list)) continue;
        for (uint32_t p = 0; p < (uint32_t)byte(list + 2); ++p) things = (things ^ ((uint32_t)byte(list + 4 + 12 * p) << 8 | (byte(list + 6 + 12 * p) & 0x23))) * 2654435761u + p;
        for (uint32_t k = 0; k < 8; k += 4) h = h * 31 + word(kCamera + 0xA0 + 8 * i + k);
    }
    return h;
}

/* Everybody keeps a slot for as long as they are there: the pictures in between (smooth motion) go from one slot to the same slot. */
struct Who {
    double x = 0, y = 0, up = 0, wide = 0;
    uint32_t record = 0;
    unsigned seen = 0;
    bool shadow = false;
    double on_screen[2] = {}, distance = 0, half_width = 0;
} s_there[kWho];
unsigned s_picture = 1;

bool wanted(const char *id) {
#ifdef __ANDROID__
    (void)id;
    return false;
#else
    return !std::strcmp(bof4_option_get(id), "true");
#endif
}

}  // namespace

bool bof4_ground_on() {
    static unsigned seen = ~0u;
    static bool on = false;
    if (seen != bof4_options_generation) { seen = bof4_options_generation; on = wanted("picture.ground"); }
    return on;
}

bool bof4_wind_on() {
    static unsigned seen = ~0u;
    static bool on = false;
    if (seen != bof4_options_generation) { seen = bof4_options_generation; on = wanted("picture.wind"); }
    return on;
}

bool bof4_light_on() {
    static unsigned seen = ~0u;
    static bool on = false;
    if (seen != bof4_options_generation) { seen = bof4_options_generation; on = wanted("picture.light"); }
    return on;
}

/* Looked at one by one: rooms, caves, nights and the blizzard are not among them. The last digit is the part of the map. */
bool bof4_open_air(uint32_t map, uint32_t section) {
    static constexpr uint32_t kPlaces[] = {
        0x02382, 0x02384, 0x02386, 0x04040, 0x04060, 0x040A0, 0x040B0, 0x040D0, 0x04130, 0x04140, 0x04150, 0x04170, 0x041C0, 0x041D0, 0x042C0, 0x042D0,
        0x042E0, 0x04310, 0x04322, 0x04323, 0x04340, 0x043E0, 0x043F0, 0x04400, 0x04410, 0x04420, 0x04430, 0x04440, 0x044A0, 0x044C0, 0x044D1, 0x04500,
        0x04560, 0x045D0, 0x04690, 0x046C0, 0x046F0, 0x04720, 0x04740, 0x04840, 0x04860, 0x04890, 0x048C0, 0x04911, 0x04913, 0x04921, 0x04930, 0x04940,
        0x04950, 0x04970, 0x04AA0, 0x080F0, 0x08140, 0x08170, 0x08180, 0x081F0, 0x08200, 0x08240, 0x08250, 0x08300, 0x08380, 0x083D0, 0x08430, 0x084A0,
        0x10000, 0x10010, 0x10020, 0x10030, 0x10060, 0x10070, 0x10080, 0x100A0, 0x100B0, 0x100C0, 0x100D0, 0x100E0, 0x100F0, 0x10100, 0x10110, 0x10120,
        0x10140, 0x10150, 0x10160, 0x10170, 0x10180, 0x10190, 0x101B0, 0x101C0, 0x101E0, 0x101F0, 0x10200, 0x10210, 0x10230, 0x10231, 0x10240, 0x10250,
        0x102A0, 0x102F0, 0x10310, 0x10340, 0x10350, 0x10360};
    static const bool everywhere = std::getenv("BOF4_LIGHT_ALL") != nullptr;
    return everywhere || std::binary_search(std::begin(kPlaces), std::end(kPlaces), map << 4 | (section & 15));
}

void bof4_light_map() {
    if (!bof4_light_needed()) return;
    if (!s_drawn) read_camera(s_camera);
    s_drawn = true;
    for (uint32_t i = 0; i < 64; ++i) for (uint32_t k = 0; k < 2; ++k) s_tables[i][k] = psx_mod_read_half(kTables + 4 * i + 2 * k);
}

/* An upright card: higher up on the screen is nearer to a camera that looks down. */
uint16_t bof4_light_far(double y, double foot_y, double foot_far) {
    static unsigned read = 0;
    if (!s_drawn && read != s_picture) { read = s_picture; read_camera(s_camera); }
    if (!s_camera.good) return 0;
    const double up = -s_camera.turn[1][1], back = s_camera.turn[2][1], at = (y - s_camera.middle[1]) / s_camera.width, start = (foot_y - s_camera.middle[1]) / s_camera.width;
    const double high = (start - at) * foot_far / (up + at * back);
    return (uint16_t)std::lround(std::clamp(foot_far + back * high - 40, 1.0, 65535.0));
}

void bof4_light_who(uint32_t record, double x, double y, double distance, double half_width) {
    Who *slot = nullptr;
    for (Who &w : s_there) if (w.record == record) slot = &w;
    if (!slot) for (Who &w : s_there) if (!w.record && (!slot || w.seen < slot->seen)) slot = &w;
    if (!slot) for (Who &w : s_there) if (!w.shadow && w.seen != s_picture) slot = &w;
    if (!slot) return;
    const bool shadow = slot->record == record && slot->shadow;
    slot->record = record, slot->seen = s_picture, slot->shadow = shadow;
    slot->on_screen[0] = x, slot->on_screen[1] = y, slot->distance = distance, slot->half_width = half_width;
}

void bof4_light_shadow(uint32_t record) {
    for (Who &w : s_there) if (w.record == record && w.seen == s_picture) w.shadow = true;
}

/* The game draws people before the map. Only when the map is drawn is it sure where the camera is: with that of the picture before,
 * everyone was a little off while walking. */
static void stand(Who &w) {
    const double seen[3] = {(w.on_screen[0] - s_camera.middle[0]) / s_camera.width * w.distance, (w.on_screen[1] - s_camera.middle[1]) / s_camera.width * w.distance, w.distance};
    double at[3];
    for (int i = 0; i < 3; ++i) { at[i] = s_camera.at[i]; for (int k = 0; k < 3; ++k) at[i] += s_camera.back[i][k] * (seen[k] - s_camera.move[k]); }
    w.x = at[0] / 2 + kShift[0], w.y = at[2] / 2 + kShift[1], w.up = at[1] / 2;
    w.wide = std::clamp(w.half_width / s_camera.width * w.distance / 2, 8.0, 160.0);
}

void bof4_light_list() {
    if (!bof4_light_needed()) return;
    static bool started = false;
    if (!started) { started = true; psx_host_set_post_texture_cb(sun_picture, nullptr); }
    if (!s_drawn || !s_camera.good) {
        for (Who &w : s_there) w.record = 0;
        s_drawn = false;
        psx_host_set_picture_uniform("u_sun", 0, 0, 0, 0);
        return;
    }
    s_drawn = false;
    tell_camera();
    /* The pictures in between mix the camera and where people are, but not how far their pictures are away. */
    static double before[3];
    double pace = 0;
    for (int i = 0; i < 3; ++i) {
        double eye = s_camera.at[i];
        for (int k = 0; k < 3; ++k) eye -= s_camera.back[i][k] * s_camera.move[k];
        pace += (eye - before[i]) * (eye - before[i]) / 4;
        before[i] = eye;
    }
    pace = std::min(std::sqrt(pace), 60.0);
    for (size_t i = 0; i < kWho; ++i) {
        const char name[] = {'u', '_', 'w', 'h', 'o', (char)('a' + i), 0};
        Who &who = s_there[i];
        const bool here = who.record && who.seen == s_picture;
        if (here) stand(who);
        else who.record = 0;
        psx_host_set_picture_uniform(name, (float)who.x, (float)who.y, (float)who.up, here ? (float)(who.shadow ? who.wide : -who.wide) : 0.0f);
    }
    ++s_picture;
    static uint32_t place = ~0u, there = 0, wait = 0;
    static bool ready = false;                         /* the mesh is of this place. While only a thing changes, the last one stays. */
    const Vec d = sun();
    uint32_t things = 0;
    const uint32_t now = about_map(things);
    if (now != place) ready = false;
    if (now != place || things != there) { place = now; there = things; wait = 4; }
    if (wait && !--wait) {
        Mesh m = make();
        std::lock_guard<std::mutex> hold(s_lock);
        s_mesh = std::move(m);
        ++s_made;
        ready = true;
    }
    psx_host_set_picture_uniform("u_sun", (float)d.x, (float)d.y, (float)d.z, ready ? (float)(1 + pace) : 0.0f);
    static const char *const names[3] = {"u_shade0", "u_shade1", "u_shade2"};
    for (int i = 0; i < 3; ++i) psx_host_set_picture_uniform(names[i], s_mesh.to_sun[4 * i], s_mesh.to_sun[4 * i + 1], s_mesh.to_sun[4 * i + 2], s_mesh.to_sun[4 * i + 3]);
}
