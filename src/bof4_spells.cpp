/* Great spells in a wide picture.
 *
 * They hide the place of the fight and show one of their own, made exactly for the old picture: a sky, a ground, a shade of colour, a
 * telescope. What fills that picture from edge to edge is drawn wider here, right before the picture is sent. Spells build it from every
 * kind of piece, so it is known by what it does: pieces of one kind, one after the other, that cover the old picture exactly once. A
 * thing in three dimensions never does that. */
#include "bof4_where.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <unordered_map>
#include <vector>

#include "bof4_options.h"
#include "bof4_room.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kPacket = us(0x80116CC0);         /* the next free packet */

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
        at = us(0x80000000) | (head & 0xFFFFFF);
    }
}

/* A spell may keep its pieces in a room of its own and only change some of them. One that still stands where it was put here, with all
 * its corners, is not moved again. (A single corner says nothing: in a ground of squares a new piece may well have one there.) */
constexpr uint32_t kRooms = us(0x80024000), kRoomsEnd = us(0x80036000);        /* the game's rooms: made anew for every picture */
std::unordered_map<uint32_t, int> s_moved;

bool kept(uint32_t at) { return at < kRooms || at >= kRoomsEnd; }

bool moved(const Piece &p) {
    if (!kept(p.at)) return false;
    for (int c = 0; c < p.corners; c++)
        if (const auto was = s_moved.find(p.at + 4 + p.step * c); was == s_moved.end() || was->second != p.x[c]) return false;
    return true;
}

void move(const Piece &p, int corner, int to) {
    const uint32_t at = p.at + 4 + p.step * corner;
    if (kept(at)) s_moved[at] = to;
    psx_mod_write_half(at, (uint16_t)to);
}

/* Shades of colour, the black around a telescope, one picture over all: what ends at the edge of the old picture now ends at the edge
 * of the wide one. */
void pull(const Piece &p, int margin) {
    if (moved(p)) return;
    if (kept(p.at)) margin = std::min(margin, (1023 - 320) / 2);           /* it cannot be cut in two for good */
    for (int c = 0; c < p.corners; c++) move(p, c, p.x[c] == 0 ? -margin : p.x[c] == 320 ? 320 + margin : p.x[c]);
    bof4_halves(p.at, p.packet);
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

/* A ground that can break: triangles all over the picture, in one or two sets of colours. Smoke and stones are drawn in between, so its
 * pieces come in many groups, some of them small: they are known by their colours. */
std::vector<uint32_t> breaking_ground(const std::vector<Piece> &all) {
    std::vector<uint32_t> colours;
    const auto first = std::find_if(all.begin(), all.end(), [](const Piece &p) { return p.textured() && !p.stored(); });
    if (first == all.end() || (first->code & ~3u) != 0x24) return colours;                /* it is behind everything else */
    int left = 32767, right = -32768, top = 32767, bottom = -32768, count = 0;
    std::unordered_map<uint32_t, int> sets;
    for (const Piece &p : all) if ((p.code & ~3u) == 0x24 && !p.stored()) sets[p.colours()]++;
    for (const Piece &p : all) {
        if ((p.code & ~3u) != 0x24 || p.stored() || sets[p.colours()] < 30) continue;
        count++;
        for (int c = 0; c < 3; c++) left = std::min(left, p.x[c]), right = std::max(right, p.x[c]), top = std::min(top, p.y[c]), bottom = std::max(bottom, p.y[c]);
    }
    if (count < 100 || left > 0 || left <= -40 || right < 320 || right >= 360 || bottom - top < 60) return colours;
    for (const auto &[set, n] : sets) if (n >= 30) colours.push_back(set);
    return colours;
}

/* A shade in a place of the spell's own that belongs to the old picture's edge: a strip from edge to edge, however low (the haze over a
 * sea), or one side of it from top to bottom, wherever the piece ends (the light a beam throws). */
bool at_the_edge(const Piece &p) {
    if (p.sprite() || !(p.code & 0x10)) return false;
    if (p.level() && p.x[0] == 0 && p.x[1] == 320) return true;
    for (const int side : {0, 320}) {
        int top = 32767, bottom = -32768;
        for (int c = 0; c < p.corners; c++) if (p.x[c] == side) top = std::min(top, p.y[c]), bottom = std::max(bottom, p.y[c]);
        if (top <= 0 && bottom >= 240) return true;
    }
    return false;
}

bool lies_on(const Piece &a, const Piece &b) {
    return a.corners == b.corners && std::equal(a.x, a.x + a.corners, b.x) && std::equal(a.y, a.y + a.corners, b.y);
}

/* Level pieces in the same colours from here on, all solid or all see-through: stars and the planet before them are two things. */
const Piece *row(const Piece *from, const Piece *last) {
    const Piece *to = from;
    while (to < last && to[1].level() && to[1].colours() == from->colours() && (!((to[1].code ^ from->code) & 2) || lies_on(to[1], *to))) to++;
    return to;
}

/* Columns side by side without a gap, each filled without one: they need not begin at the same height (a sky full of stars). */
bool in_columns(const Piece *from, const Piece *to, const Group &g) {
    struct Column { int left, right, top, bottom; double area; };
    std::vector<Column> all;
    for (const Piece *p = from; p <= to; p++) {
        const int right = p->x[1], top = p->y[0], bottom = p->y[p->corners == 2 ? 1 : 2];
        const auto c = std::find_if(all.begin(), all.end(), [&](const Column &a) { return a.left == p->x[0] && a.right == right; });
        if (c == all.end()) all.push_back({p->x[0], right, top, bottom, p->area()});
        else c->top = std::min(c->top, top), c->bottom = std::max(c->bottom, bottom), c->area += p->area();
    }
    if (all.size() < 4) return false;
    std::sort(all.begin(), all.end(), [](const Column &a, const Column &b) { return a.left < b.left; });
    int at = g.left;
    for (const Column &c : all) {
        if (c.left != at || c.bottom - c.top < 60 || std::abs(c.area - (double)(c.right - c.left) * (c.bottom - c.top)) > 1) return false;
        at = c.right;
    }
    return true;
}

/* The background these pieces begin with, if they do: its last piece. Those of a figure may follow right after. A second picture that lies
 * exactly on a piece (the clouds of a planet) belongs to it. */
const Piece *background(const Group &g) {
    const Piece *end = nullptr;
    Group part(g.first, g.first);
    for (const Piece *p = g.first; p <= g.last && p->level() && p->colours() == g.first->colours(); p++) {
        if (p != g.first && lies_on(*p, p[-1])) {
            if (end == p - 1) end = p;
            continue;
        }
        if (p != g.first) part.add(*p);
        if (part.across() && std::abs(part.area / ((double)(part.right - part.left) * (part.bottom - part.top)) - 1) < 0.002) end = p;
        else if (part.across() && !p->sprite() && p == g.last && in_columns(g.first, p, part)) end = p;
    }
    return end;
}

/* A painted sky or ground: as much wider as it takes to bring what stood at left and right to the edges of the wide picture, seen from
 * the middle. One that moves is so without a jump. */
void stretch(const Piece *from, const Piece *to, int margin, int left = 0, int right = 320) {
    const double half_wide = 160 + margin, by = std::max({1.0, left < 160 ? half_wide / (160 - left) : 1.0, right > 160 ? half_wide / (right - 160) : 1.0});
    if (by == 1) return;
    for (const Piece *p = from; p <= to; p++) {
        if (moved(*p)) continue;
        for (int c = 0; c < p->corners; c++) move(*p, c, 160 + (int)std::lround((p->x[c] - 160) * by));
        if (kept(p->at)) continue;
        bof4_within_reach(p->at, margin);
        bof4_halves(p->at, p->packet);
    }
}

/* A cloud that is cut at the old edge stands still beside it. A piece that also stands elsewhere (a glow that sways, a planet that comes
 * closer) only happens to end there for a moment, and must not grow and shrink again. */
std::unordered_map<uint64_t, int> s_stands;
bool stands(const Piece &p) {
    if (moved(p)) return true;
    constexpr int kSways = -1;
    const int where = p.x[0] * 0x10000 + (p.x[1] & 0xFFFF);
    const auto piece = s_stands.try_emplace(((uint64_t)p.page << 2 | (p.code >> 1 & 1)) << 32 | psx_mod_read_word(p.at + 8), where).first;
    if (piece->second != where) piece->second = kSways;
    return piece->second != kSways;
}

/* A painting larger than a page of the video memory is two pieces or more side by side, and each may have colours of its own: the last of them. */
const Piece *painting(const Piece *from, const Piece *last) {
    if (from->sprite()) return nullptr;
    const Piece *to = from;
    while (to < last && to[1].level() && to[1].y[0] == from->y[0] && to[1].y[2] == from->y[2] && !((to[1].code ^ from->code) & 2)) to++;
    const Group all(from, to);
    return to > from && all.across() && std::abs(all.area / ((double)(all.right - all.left) * (all.bottom - all.top)) - 1) < 0.002 ? to : nullptr;
}

/* Pieces of our own, drawn right after a packet of the game: in the room the game makes its pieces in, while there is some left. */
struct Room {
    uint32_t next = psx_mod_read_word(kPacket), last;
    const uint32_t end = bof4_room_end();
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
    const uint32_t used = from->stored() ? 0xFFFF : 0xFFFFFFFF;      /* a stored picture has no colours to choose: what stands there is left over */
    std::vector<const Piece *> done;
    for (const Piece *p = from; p <= to; p++) {
        const int width = p->x[1] - p->x[0];
        const auto same = [&](const Piece *q) { return q->page == p->page && q->y[0] == p->y[0] && q->y[2] == p->y[2] && q->x[1] - q->x[0] == width && !((word(*q, 2) ^ word(*p, 2)) & used) && !((word(*q, 8) ^ word(*p, 8)) & 0xFFFF); };
        if (width < 64 || std::find_if(done.begin(), done.end(), same) != done.end()) continue;
        int left = p->x[0], right = p->x[1];
        for (const Piece *q = from; q <= to; q++)
            for (const Piece *r = from; r <= to; r++)
                if (same(r)) { if (r->x[0] == right) right = r->x[1]; if (r->x[1] == left) left = r->x[0]; }
        if (right - left < 2 * width || left > 0 || right < 320) continue;
        done.push_back(p), any = true;
        const Piece *last = p;                         /* other clouds may pass in front of these */
        for (const Piece *q = p; q <= to; q++) if (same(q)) last = q;
        Room room(last->packet);
        const auto put = [&](int x) {
            uint32_t w[9];
            for (int i = 0; i < 9; i++) w[i] = word(*p, i);
            for (int c = 0; c < 4; c++) w[1 + 2 * c] = point(x + p->x[c] - p->x[0], p->y[c]);
            if (const uint32_t at = room.add({w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8]})) bof4_within_reach(at + 4, margin);
        };
        for (int x = left - width; x + width > -margin; x -= width) put(x);
        for (int x = right; x < 320 + margin; x += width) put(x);
    }
    return any;
}

}  // namespace

/* The full moon behind a dragon: the old picture shows only 184 of the 256 columns of its painting. The others are the rest of the moon and
 * the night beside it, so it is shown whole, not stretched. at: the first word of the piece. */
int bof4_moon(uint32_t at) {
    const auto across = [at](int corner) { return (int)psx_mod_read_byte(at + 8 + 8 * corner); };
    if ((psx_mod_read_byte(at + 3) & ~3) != 0x2C || (psx_mod_read_half(at + 18) & 0x9FF) != 0x99 || psx_mod_read_half(at + 10) != 0x7E80 ||
        across(0) || across(2) || across(1) != across(3)) return false;
    if (across(1) != 184) return across(1) == 255;     /* 255: done already */
    for (const int corner : {1, 3}) {
        psx_mod_write_half(at + 4 + 8 * corner, (uint16_t)(320 + (255 - 184) * 320 / 184));
        psx_mod_write_byte(at + 8 + 8 * corner, 255);
    }
    return true;
}

void bof4_spells_send(uint32_t list, int place) {
    const int margin = psx_mod_widescreen_view_x_margin();
    if (margin <= 0) return s_moved.clear();
    if (s_moved.size() > 20000) s_moved.clear();
    if (place) s_stands.clear();                       /* the next spell */
    static std::vector<Piece> all;
    all.clear();
    read_list(list, margin, all);
    const std::vector<uint32_t> broken = breaking_ground(all);
    for (size_t i = 0, next; i < all.size(); i = next) {
        for (next = i + 1; next < all.size() && (all[next].code & ~3u) == (all[i].code & ~3u) && all[next].stored() == all[i].stored();) next++;
        const Group g(&all[i], &all[next - 1]);
        if (!g.first->textured()) {
            /* A single one in one colour over the whole picture the toolkit has widened already. */
            const bool done = g.count() == 1 && !(g.first->code & 0x10) && g.top <= 0 && g.bottom >= 240;
            if (!g.first->sprite() && g.left == 0 && g.right == 320 && g.across() && !done) for (const Piece *p = g.first; p <= g.last; p++) pull(*p, margin);
            else if (!place) for (const Piece *p = g.first; p <= g.last; p++) if (at_the_edge(*p)) pull(*p, margin);
            continue;
        }
        const bool stored = g.first->stored();
        bool pulled = false;
        for (const Piece *p = g.first; p <= g.last; p++) {
            if (bof4_moon(p->at)) pulled = true;
            else if (p->corners == 4 && p->level() && p->x[0] == 0 && p->x[1] == 320 && std::abs(p->y[2] - p->y[0]) >= 60) pull(*p, margin), pulled = true;
            /* The last picture of the place, whole or in squares: the toolkit has its sides. */
            if (stored && p->level() && (p->x[0] == 0 || p->x[1] == 320)) psx_mod_tag_feedback_rect(p->at - 4);
        }
        if (stored && !pulled && !g.first->sprite() && std::all_of(g.first, g.last + 1, [](const Piece &p) { return p.level(); })) go_on(g.first, g.last, margin);
        if (pulled || stored) continue;
        if ((g.first->code & ~3u) == 0x24) {
            for (const Piece *p = g.first; p <= g.last; p++)
                if (std::find(broken.begin(), broken.end(), p->colours()) != broken.end()) stretch(p, p, margin);
            continue;
        }
        for (const Piece *p = g.first, *to; p <= g.last; p = to + 1) {
            to = p->level() ? row(p, g.last) : p;
            if (!p->level() || (!p->sprite() && go_on(p, to, margin))) continue;
            const Piece *end = background(Group(p, to)), *solid = p;
            if (!end && (end = painting(p, g.last))) to = end;
            if (!end && p->code & 2 && to < g.last && to[1].level() && to[1].colours() == p->colours()) {
                /* The air around a planet is see-through and drawn before it. */
                const Piece *next_to = row(to + 1, g.last), *planet = background(Group(to + 1, next_to));
                if (planet) {
                    const Group air(p, to), ground(to + 1, planet);
                    if (air.left >= ground.left && air.right <= ground.right) solid = to + 1, to = next_to, end = planet;
                }
            }
            if (!end) {
                /* Single clouds, cut where the old picture ends. */
                if (!place && !p->sprite())
                    for (const Piece *q = p; q <= to; q++)
                        if (q->x[1] - q->x[0] >= 80 && q->y[2] - q->y[0] >= 48 && stands(*q) && (q->x[0] == 0) != (q->x[1] == 320)) stretch(q, q, margin);
                continue;
            }
            const Group ground(solid, end);
            p->sprite() ? widen_tiles(ground, margin) : stretch(p, end, margin, ground.left, ground.right);
        }
    }
}
