/* No dark dots along the edges of tiles when the world is drawn sharper than the PlayStation did.
 *
 * Many tiles use a slanted half of a square picture, and what lies beyond the slant is black, or empty. The edge runs through the middle
 * of the last dots of the picture, so half of each black one belongs to the tile. The console, with its big dots, hardly ever showed
 * one. Drawn sharper they are a row of small black triangles along a cliff or a roof. Here such an edge goes one dot of the
 * picture inwards: where the tile is stays the same, only what it shows begins a dot later. */
#include "bof4_where.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <set>

#include "bof4_options.h"
#include "bof4_room.h"
#include "gpu.h"
#include "gpu_render.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kMode = us(0x80114850), kMap = us(0x8011C944);
constexpr int kDark = 9, kStep = 21;                   /* red, green and blue together, of 93: what counts as black, and how much lighter the tile is beside it */

struct Key { std::array<uint8_t, 8> uv; uint32_t colours, count; auto operator<=>(const Key &) const = default; };
std::map<Key, std::array<uint8_t, 8>> s_known;
std::set<Key> s_done;                                  /* already moved: some lists are sent twice */

/* The game loads its tiles, so they lie in our own memory. gpu_vram_peek would have everything the graphics card has drawn fetched back first: 1 ms here, but in
 * exclusive full screen the driver keeps up to three pictures waiting, and the game stood still until they were shown. */
uint16_t dot(int x, int y) { return x >= 0 && x < 1024 && y >= 0 && y < 512 ? gpu_get_vram()[y * 1024 + x] : 0; }

int light(int x, int y, uint32_t clut, uint32_t page) {
    const int deep = (int)(page >> 7 & 3), px = (int)(page & 15) * 64, py = (int)(page >> 4 & 1) * 256;
    uint16_t c = dot(px + (deep >= 2 ? x : deep ? x / 2 : x / 4), py + y);
    if (deep < 2) c = dot((int)(clut & 63) * 16 + (deep ? c >> (x & 1) * 8 & 255 : c >> (x & 3) * 4 & 15), (int)(clut >> 6 & 511));
    return c ? (c & 31) + (c >> 5 & 31) + (c >> 10 & 31) : -kStep;      /* 0 is a hole: whatever is behind would show */
}

/* Does the edge from a to b cut through dark dots that belong to nobody? `in`: a corner on the tile's side of it. Most of them have to be dark,
 * or everything further out: a floor of planks with holes between them goes on beyond its edge. */
bool dark(const std::array<uint8_t, 8> &uv, int a, int b, int in, uint32_t clut, uint32_t page) {
    const float ax = uv[2 * a], ay = uv[2 * a + 1], dx = uv[2 * b] - ax, dy = uv[2 * b + 1] - ay, length = std::hypot(dx, dy);
    if (std::fabs(dx) < 1 || std::fabs(dy) < 1) return false;      /* straight: it ends between two dots */
    float nx = -dy / length, ny = dx / length;
    if ((uv[2 * in] - ax) * nx + (uv[2 * in + 1] - ay) * ny < 0) nx = -nx, ny = -ny;
    const int n = (int)(length * 2);
    int cut = 0, black = 0, beside = 0, beyond = 0;
    for (int i = 1; i < n; ++i) {
        const float x = ax + dx * (float)i / (float)n + nx * .15f, y = ay + dy * (float)i / (float)n + ny * .15f;
        const int u = (int)x, v = (int)y;
        beyond += light(std::clamp((int)(x - nx * 1.8f), 0, 255), std::clamp((int)(y - ny * 1.8f), 0, 255), clut, page) <= kDark;
        if (((float)u + .5f - ax) * nx + ((float)v + .5f - ay) * ny > 0) continue;      /* its middle is on the tile: painted on purpose */
        const int here = light(u, v, clut, page);
        ++cut;
        if (here > kDark) continue;
        ++black;
        const int iu = std::clamp((int)(x + nx * 1.1f), 0, 255), iv = std::clamp((int)(y + ny * 1.1f), 0, 255);
        if (light(iu, iv, clut, page) >= here + kStep) ++beside;
    }
    return beside && (black * 3 >= cut * 2 || beyond * 5 >= (n - 1) * 4);
}

/* One dot from corner `from` towards corner `to`. */
void go(std::array<uint8_t, 8> &out, const std::array<uint8_t, 8> &uv, int from, int to) {
    const int dx = uv[2 * to] - uv[2 * from], dy = uv[2 * to + 1] - uv[2 * from + 1], most = std::max(std::abs(dx), std::abs(dy));
    if (most < 3) return;
    out[2 * from] = (uint8_t)(uv[2 * from] + std::lround((float)dx / (float)most));
    out[2 * from + 1] = (uint8_t)(uv[2 * from + 1] + std::lround((float)dy / (float)most));
}

const std::array<uint8_t, 8> &fitted(const Key &key) {
    const auto [it, fresh] = s_known.try_emplace(key, key.uv);
    if (!fresh) return it->second;
    static constexpr int kRound[2][4] = {{0, 1, 2, 2}, {0, 1, 3, 2}};      /* the corners in the order one walks around */
    const int n = (int)key.count;
    const int *round = kRound[n == 4];
    std::array<uint8_t, 8> out = key.uv;
    for (int i = 0; i < n; ++i) {
        const int before = round[(i + n - 1) % n], a = round[i], b = round[(i + 1) % n], after = round[(i + 2) % n];
        if (!dark(key.uv, a, b, after, key.colours & 0x7FFF, key.colours >> 16)) continue;
        go(out, key.uv, a, before);
        go(out, key.uv, b, after);
    }
    if (out != key.uv) s_done.insert(Key{out, key.colours, key.count});
    return it->second = out;
}

}  // namespace

void bof4_edges_list(uint32_t list) {
    if (gr_scale() < 2) return;
    static uint32_t place = 0;
    static int pictures = 0;
    if (const uint32_t now = (uint32_t)psx_mod_read_half(kMode) << 16 | psx_mod_read_half(kMap); now != place || bof4_picture_loaded()) place = now, s_known.clear(), s_done.clear();
    if (++pictures % 30 == 0) s_known.clear();         /* other pictures may have come in the same places */
    for (int i = 0; i < 20000; ++i) {
        const uint32_t at = us(0x80000000) | (list & 0xFFFFFC), tag = psx_mod_read_word(at), length = tag >> 24;
        const uint32_t kind = length ? psx_mod_read_byte(at + 7) : 0;
        if ((kind & 0xE4) == 0x24) {
            const uint32_t step = 8 + (kind & 0x10 ? 4 : 0), count = kind & 8 ? 4 : 3;
            if (length * 4 >= 4 + count * step - (kind & 0x10 ? 4 : 0)) {
                Key key{{}, (psx_mod_read_half(at + 14) & 0x7FFFu) | (psx_mod_read_half(at + 14 + step) & 0x19Fu) << 16, count};
                bool slanted = false;
                for (uint32_t c = 0; c < count; ++c) {
                    const uint32_t uv = psx_mod_read_half(at + 12 + step * c);
                    key.uv[2 * c] = (uint8_t)uv, key.uv[2 * c + 1] = (uint8_t)(uv >> 8);
                }
                for (uint32_t c = 0; c < count && !slanted; ++c) {
                    const uint32_t d = count == 4 ? (c == 0 ? 1 : c == 1 ? 3 : c == 3 ? 2 : 0) : (c + 1) % 3;
                    slanted = key.uv[2 * c] != key.uv[2 * d] && key.uv[2 * c + 1] != key.uv[2 * d + 1];
                }
                if (slanted && !s_done.contains(key)) {
                    const auto &to = fitted(key);
                    if (to != key.uv) for (uint32_t c = 0; c < count; ++c) psx_mod_write_half(at + 12 + step * c, (uint16_t)(to[2 * c] | to[2 * c + 1] << 8));
                }
            }
        }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) break;
        list = tag;
    }
}
