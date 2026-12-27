/* Great spells in a wide picture.
 *
 * They hide the place of the fight and show one of their own, made exactly for the old picture: a sky, a ground, a shade of colour, a
 * telescope. What fills that picture from edge to edge is drawn wider here, right before the picture is sent. Spells build it from every
 * kind of piece, so it is known by what it does: pieces of one kind, one after the other, that cover the old picture exactly once. A
 * thing in three dimensions never does that. */
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <unordered_map>
#include <vector>

#include "bof4_options.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kPacket = 0x80116CC0, kBuffer = 0x80114A04;         /* the next free packet; which of the two rooms for them */

int half(uint32_t at) { return (int16_t)psx_mod_read_half(at); }
uint32_t point(int x, int y) { return (uint32_t)(x & 0xFFFF) | (uint32_t)y << 16; }

struct Piece {
    uint32_t at, packet, code, page;                   /* its first word, the packet it is in, what it is, the drawing mode */
    int corners, step;                                 /* a sprite has 2: from and to */
    int x[4], y[4];
    bool sprite() const { return code >> 5 == 3; }
    bool textured() const { return code & 4; }
    uint32_t colours() const { return psx_mod_read_half(at + 10); }
    bool stored() const { return textured() && (page >> 7 & 3) == 2; }
    bool level() const { return corners == 2 || (corners == 4 && x[0] == x[2] && x[1] == x[3] && y[0] == y[1] && y[2] == y[3]); }
    double area() const {
        if (corners == 2) return (double)(x[1] - x[0]) * (y[1] - y[0]);
        const auto half_of = [&](int a, int b, int c) { return std::abs((double)(x[b] - x[a]) * (y[c] - y[a]) - (double)(x[c] - x[a]) * (y[b] - y[a])) / 2; };
        return half_of(0, 1, 2) + (corners == 4 ? half_of(1, 2, 3) : 0);
    }
};

/* All pieces of a list, in the order they are drawn. */
void read_list(uint32_t at, int margin, std::vector<Piece> &all) {
    uint32_t page = 0;
    for (int n = 0; n < 8192; n++) {
        const uint32_t head = psx_mod_read_word(at), packet = at;
        uint32_t i = at + 4;
        const uint32_t end = i + 4 * (head >> 24);
        while (i < end) {
            const uint32_t word = psx_mod_read_word(i), code = word >> 24;
            if (code == 0xE1) page = word & 0x9FF;
            if (code == 0 || (code >= 0xE1 && code <= 0xE6)) { i += 4; continue; }
            if (code == 0x80) { i += 16; continue; }
            if (code == 0x02) { i += 12; continue; }
            Piece p{i, packet, code, page, 0, 0, {}, {}};
            if (code >> 5 == 1) {
                const bool textured = code & 4, shaded = code & 0x10;
                p.corners = code & 8 ? 4 : 3;
                p.step = 4 * (1 + textured + shaded);
                if (textured) p.page = page = psx_mod_read_half(i + 10 + p.step) & 0x9FF;
                for (int c = 0; c < p.corners; c++) p.x[c] = half(i + 4 + p.step * c), p.y[c] = half(i + 6 + p.step * c);
                i += 4 * (1 + p.corners + (textured ? p.corners : 0) + (shaded ? p.corners - 1 : 0));
            } else if (code >> 5 == 3) {
                static constexpr int sizes[] = {0, 1, 8, 16};
                const int size = sizes[code >> 3 & 3];
                const uint32_t shape = i + (code & 4 ? 12 : 8);
                p.corners = 2;
                p.x[0] = half(i + 4), p.y[0] = half(i + 6);
                p.x[1] = p.x[0] + (size ? size : half(shape)), p.y[1] = p.y[0] + (size ? size : half(shape + 2));
                i = shape + (size ? 0 : 4);
            } else if (code >> 5 == 2 && !(code & 8)) {
                i += 4 * (3 + (code >> 4 & 1));
                continue;
            } else {
                break;                                 /* a line of many points: nothing else is in its packet */
            }
            const auto [left, right] = std::minmax_element(p.x, p.x + p.corners);
            const auto [top, bottom] = std::minmax_element(p.y, p.y + p.corners);
            if (*right > -margin && *left < 320 + margin && *bottom > 0 && *top < 240) all.push_back(p);      /* some are parked far outside */
        }
        if (head & 0x800000) return;
        at = 0x80000000 | (head & 0xFFFFFF);
    }
}

/* A spell may keep its pieces in a room of its own and only change some of them. One that still stands where it was put here is not
 * moved again. */
constexpr uint32_t kRooms = 0x80024000, kRoomsEnd = 0x80036000;        /* the game's rooms: made anew for every picture */
std::unordered_map<uint32_t, int> s_moved;

void move(uint32_t at, int from, int to) {
    if (at < kRooms || at >= kRoomsEnd) {
        const auto [was, fresh] = s_moved.try_emplace(at, to);
        if (!fresh && was->second == from) return;
        was->second = to;
    }
    psx_mod_write_half(at, (uint16_t)to);
}

/* Shades of colour, the black around a telescope, one picture over all: what ends at the edge of the old picture now ends at the edge
 * of the wide one. */
void pull(const Piece &p, int margin) {
    for (int c = 0; c < p.corners; c++)
        if (p.x[c] == 0 || p.x[c] == 320) move(p.at + 4 + p.step * c, p.x[c], p.x[c] ? 320 + margin : -margin);
}

/* Pieces of one kind, one after the other. */
struct Group {
    const Piece *first, *last;
    int left = 32767, right = -32768, top = 32767, bottom = -32768;
    double area = 0;
    int count() const { return (int)(last - first) + 1; }
    void add(const Piece &p) {
        last = &p;
        area += p.area();
        for (int c = 0; c < p.corners; c++) {
            left = std::min(left, p.x[c]), right = std::max(right, p.x[c]);
            top = std::min(top, p.y[c]), bottom = std::max(bottom, p.y[c]);
        }
    }
    Group(const Piece *from, const Piece *to) : first(from), last(from) { for (; from <= to; from++) add(*from); }
    bool across() const { return left <= 0 && right >= 320 && bottom - top >= 60; }
};

/* The background these pieces begin with, if they do: its last piece. Those of a figure may follow right after. */
const Piece *background(const Group &g) {
    if ((g.first->code & ~3u) == 0x24) return g.count() >= 100 && g.across() && g.left > -40 && g.right < 360 ? g.last : nullptr;       /* a ground that can break */
    const Piece *end = nullptr;
    Group part(g.first, g.first);
    for (const Piece *p = g.first; p <= g.last && p->level() && p->colours() == g.first->colours(); p++) {
        if (p != g.first) part.add(*p);
        if (part.across() && std::abs(part.area / ((double)(part.right - part.left) * (part.bottom - part.top)) - 1) < 0.002) end = p;
    }
    return end;
}

/* A painted sky or ground: as much wider as it takes to bring what stood at left and right to the edges of the wide picture, seen from
 * the middle. One that moves is so without a jump. */
void stretch(const Piece *from, const Piece *to, int margin, int left = 0, int right = 320) {
    const double half_wide = 160 + margin, by = std::max({1.0, left < 160 ? half_wide / (160 - left) : 1.0, right > 160 ? half_wide / (right - 160) : 1.0});
    if (by == 1) return;
    for (const Piece *p = from; p <= to; p++)
        for (int c = 0; c < p->corners; c++) move(p->at + 4 + p->step * c, p->x[c], 160 + (int)std::lround((p->x[c] - 160) * by));
}

/* Pieces of our own, drawn right after a packet of the game: in the room the game makes its pieces in, while there is some left. */
struct Room {
    uint32_t next = psx_mod_read_word(kPacket), last;
    const uint32_t end = 0x8002CFCC + 0x9000 * psx_mod_read_byte(kBuffer);
    explicit Room(uint32_t after) : last(after) {}
    uint32_t add(std::initializer_list<uint32_t> words) {
        const uint32_t at = next;
        if (at + 4 + 4 * words.size() + 0x100 > end) return 0;
        psx_mod_write_word(at, (uint32_t)words.size() << 24 | (psx_mod_read_word(last) & 0xFFFFFF));
        psx_mod_write_word(last, (psx_mod_read_word(last) & 0xFF000000) | (at & 0xFFFFFF));
        for (const uint32_t word : words) psx_mod_write_word(next += 4, word);
        psx_mod_write_word(kPacket, next += 4);
        return last = at;
    }
};

uint32_t word(const Piece &p, int n) { return psx_mod_read_word(p.at + 4 * n); }

/* A ground painted in one picture and laid with small sprites: whole pages of it, as much wider as the picture is, over them. Its last
 * column is black on the original, so it ends just outside. */
void widen_tiles(const Group &g, int margin) {
    struct Sheet { uint32_t page; int x, y, left, right, top, bottom; };
    std::vector<Sheet> sheets;
    for (const Piece *p = g.first; p <= g.last; p++) {
        const uint32_t uv = word(*p, 2);
        const int x = p->x[0] - (int)(uv & 0xFF), y = p->y[0] - (int)(uv >> 8 & 0xFF);
        auto s = std::find_if(sheets.begin(), sheets.end(), [&](const Sheet &a) { return a.page == p->page && a.x == x && a.y == y; });
        if (s == sheets.end()) sheets.push_back({p->page, x, y, p->x[0], p->x[1], p->y[0], p->y[1]});
        else s->left = std::min(s->left, p->x[0]), s->right = std::max(s->right, p->x[1]), s->top = std::min(s->top, p->y[0]), s->bottom = std::max(s->bottom, p->y[1]);
    }
    if (sheets.size() > 4) return;
    Room room(g.last->packet);
    const uint32_t colour = (word(*g.first, 0) & 0x3FFFFFF) | 0x2C000000, clut = word(*g.first, 2) & 0xFFFF0000;
    const auto wide = [&](int x) { return 160 + (int)std::lround((x - 160) * (161 + margin) / 160.0); };
    for (const Sheet &s : sheets) {
        const uint32_t u0 = s.left - s.x, u1 = std::min(s.right - s.x, 255), v0 = s.top - s.y, v1 = std::min(s.bottom - s.y, 255);
        room.add({colour, point(wide(s.left), s.top), clut | v0 << 8 | u0, point(wide(s.right), s.top), s.page << 16 | v0 << 8 | u1,
                  point(wide(s.left), s.bottom), v1 << 8 | u0, point(wide(s.right), s.bottom), v1 << 8 | u1});
    }
}

/* Clouds that pass by: the same piece twice, side by side. It goes on to both sides. */
bool go_on(const Piece *from, const Piece *to, int margin) {
    bool any = false;
    std::vector<const Piece *> done;
    for (const Piece *p = from; p <= to; p++) {
        const int width = p->x[1] - p->x[0];
        const auto same = [&](const Piece *q) { return q->page == p->page && q->y[0] == p->y[0] && q->y[2] == p->y[2] && q->x[1] - q->x[0] == width && word(*q, 2) == word(*p, 2) && !((word(*q, 8) ^ word(*p, 8)) & 0xFFFF); };
        if (width < 64 || std::find_if(done.begin(), done.end(), same) != done.end()) continue;
        int left = p->x[0], right = p->x[1];
        for (const Piece *q = from; q <= to; q++)
            for (const Piece *r = from; r <= to; r++)
                if (same(r)) { if (r->x[0] == right) right = r->x[1]; if (r->x[1] == left) left = r->x[0]; }
        if (right - left < 2 * width || left > 0 || right < 320) continue;
        done.push_back(p), any = true;
        Room room(to->packet);
        const auto put = [&](int x) {
            uint32_t w[9];
            for (int i = 0; i < 9; i++) w[i] = word(*p, i);
            for (int c = 0; c < 4; c++) w[1 + 2 * c] = point(x + p->x[c] - p->x[0], p->y[c]);
            room.add({w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8]});
        };
        for (int x = left - width; x + width > -margin; x -= width) put(x);
        for (int x = right; x < 320 + margin; x += width) put(x);
    }
    return any;
}

/* The last picture of the place, kept as a whole and shown in squares that fly apart or turn over: while one at the edge is in its
 * place, so is what the toolkit has kept beside it. A sprite of one column calls for that; upside down it takes one for every row. */
void keep_sides(const Group &g) {
    Room room(g.last->packet);
    uint32_t page = ~0u;
    for (const Piece *p = g.first; p <= g.last; p++) {
        if (p->code != 0x2C || !p->level() || (p->x[0] != 0 && p->x[1] != 320) || p->x[1] - p->x[0] > 64) continue;
        const uint32_t uv = word(*p, 2);
        const int right = p->x[0] != 0, height = p->y[2] - p->y[0], rows = height > 0 ? 1 : -height;
        if ((int)((word(*p, 4) & 0xFF) - (uv & 0xFF)) != p->x[1] - p->x[0] || (int)((word(*p, 6) >> 8 & 0xFF) - (uv >> 8 & 0xFF)) != std::abs(height)) continue;
        if (p->page != page && !room.add({0xE1000000 | (page = p->page)})) return;
        for (int k = 0; k < rows; k++) {
            const int y = height > 0 ? p->y[0] : p->y[0] - 1 - k, v = height > 0 ? 0 : k + 1, column = right * (p->x[1] - p->x[0] - 1);
            const uint32_t at = room.add({(word(*p, 0) & 0xFFFFFF) | 0x64000000, point(p->x[0] + column, y), uv + (uint32_t)(v << 8 | column), (uint32_t)std::max(height, 1) << 16 | 1});
            if (!at) return;
            psx_mod_tag_feedback_rect(at);
        }
    }
    if (page != ~0u && page != g.last->page) room.add({0xE1000000 | g.last->page});
}

}  // namespace

void bof4_spells_send(uint32_t list, int place) {
    const int margin = psx_mod_widescreen_view_x_margin();
    if (margin <= 0) return s_moved.clear();
    if (s_moved.size() > 20000) s_moved.clear();
    static std::vector<Piece> all;
    all.clear();
    read_list(list, margin, all);
    bool behind = true, broken = false;                /* so far there were only backgrounds: the next pieces may be one too */
    for (size_t i = 0, next; i < all.size(); i = next) {
        for (next = i + 1; next < all.size() && (all[next].code & ~3u) == (all[i].code & ~3u) && all[next].stored() == all[i].stored();) next++;
        const Group g(&all[i], &all[next - 1]);
        if (!g.first->textured()) {
            /* A single one in one colour over the whole picture the toolkit has widened already. */
            const bool done = g.count() == 1 && !(g.first->code & 0x10) && g.top <= 0 && g.bottom >= 240;
            if (!g.first->sprite() && g.left == 0 && g.right == 320 && g.across() && !done) for (const Piece *p = g.first; p <= g.last; p++) pull(*p, margin);
            continue;
        }
        const bool stored = g.first->stored();
        bool pulled = false;
        for (const Piece *p = g.first; p <= g.last; p++) {
            if (p->corners == 4 && p->level() && p->x[0] == 0 && p->x[1] == 320 && std::abs(p->y[2] - p->y[0]) >= 60) pull(*p, margin), pulled = true;
            /* The last picture of the place, kept as a whole: the toolkit has its sides. */
            if (stored && p->sprite() && (p->x[0] == 0 || p->x[1] == 320) && p->y[1] - p->y[0] >= 200) psx_mod_tag_feedback_rect(p->at - 4);
        }
        if (pulled) continue;
        if (stored) { if (!g.first->sprite()) keep_sides(g); continue; }
        if ((g.first->code & ~3u) == 0x24) {
            const Piece *end = behind || broken ? background(g) : nullptr;
            behind = false;
            if (end) stretch(g.first, g.last, margin), broken = true;        /* the ground under a broken one comes later */
            continue;
        }
        behind = false;
        for (const Piece *p = g.first, *to; p <= g.last; p = to + 1) {
            for (to = p; to < g.last && p->level() && to[1].level() && to[1].colours() == p->colours();) to++;
            if (!p->level() || (!p->sprite() && go_on(p, to, margin))) continue;
            const Piece *end = background(Group(p, to));
            if (!end) {
                /* Single clouds, cut where the old picture ends. */
                if (!place && !p->sprite())
                    for (const Piece *q = p; q <= to; q++)
                        if ((q->x[0] == 0) != (q->x[1] == 320) && q->x[1] - q->x[0] >= 80 && q->y[2] - q->y[0] >= 48) stretch(q, q, margin);
                continue;
            }
            const Group ground(p, end);
            p->sprite() ? widen_tiles(ground, margin) : stretch(p, end, margin, ground.left, ground.right);
        }
    }
}
