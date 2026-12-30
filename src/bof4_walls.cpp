/* Walls and roofs that fade where they hide the leader.
 *
 * The PlayStation draws a picture from back to front, from one long list. So whatever comes after the leader on that list
 * and lies over them hides them. When enough of them is hidden, those pieces of the map become half see-through, in a circle
 * around them that opens and closes softly. The PlayStation can only draw see-through what is marked so in its colours; the
 * marked copies go to three rows of video memory which the game leaves empty.
 * They go there between two pictures: sent right before a list, they stop the sides of a wide picture. */
#include "bof4_where.h"
#include <algorithm>
#include <cmath>
#include <vector>

#include "bof4_options.h"
#include "bof4_walls.h"
#include "cpu_state.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kPieces = 0x1F80006C, kPiece = 52;                 /* the next free piece of the map; the size of one */
constexpr uint32_t kMode = us(0x80114850), kLeader = us(0x801172AF), kParty = us(0x80116FB0), kMember = 0xFC, kShown = 0x54;
constexpr uint32_t kColours = us(0x80036000), kFirstRow = 240, kSecondRow = 496;       /* 16 rows of 256 colours each, as in video memory */
constexpr uint32_t kLoadImage = us(0x8016BBBC), kFree = us(0x8001D000);       /* (rectangle, picture); the game keeps nothing there */
constexpr int kRows = 3, kRow = 501;                   /* the empty rows of video memory */
constexpr double kWide = 46;                           /* the circle, in dots of the PlayStation's picture */
enum { FIELD = 2, MESSAGE = 4, TURNING = 6 };

double s_open;                                         /* how far the circle is open, 0 to 1 */
bool s_hidden;
uint32_t s_from, s_to;                                 /* the leader's own pieces in this picture */

struct Point { double x, y; };
struct Piece { uint32_t at; Point corner[4]; };        /* the corners go round */

bool wanted(void) {
    static unsigned seen = ~0u;
    static bool on;
    if (seen != bof4_options_generation) {
        seen = bof4_options_generation;
        on = bof4_option_index("picture.walls") != 0;
    }
    return on;
}

double side(Point a, Point b, Point p) { return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x); }

bool covers(const Piece &piece, Point p) {
    int plus = 0, minus = 0;
    for (int i = 0; i < 4; i++) {
        const double s = side(piece.corner[i], piece.corner[(i + 1) & 3], p);
        plus += s > 0;
        minus += s < 0;
    }
    return !plus || !minus;
}

double distance(const Piece &piece, Point p) {
    if (covers(piece, p)) return 0;
    double best = 1e9;
    for (int i = 0; i < 4; i++) {
        const Point a = piece.corner[i], b = piece.corner[(i + 1) & 3];
        const double dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
        const double t = length ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / length, 0.0, 1.0) : 0;
        best = std::min(best, std::hypot(a.x + t * dx - p.x, a.y + t * dy - p.y));
    }
    return best;
}

Point corner(uint32_t at) { return {(double)(int16_t)psx_mod_read_half(at), (double)(int16_t)psx_mod_read_half(at + 2)}; }

/* The list goes over to its next piece; every piece of the map on it that comes after the leader. */
std::vector<Piece> in_front(uint32_t list) {
    std::vector<Piece> out;
    const uint32_t end = psx_mod_read_word(kPieces), from = end & 0x1FFFFF;
    bool past = false;
    for (int n = 0; n < 20000; n++) {
        const uint32_t at = us(0x80000000) | (list & 0x1FFFFC), head = psx_mod_read_word(at);
        if (at >= s_from && at < s_to) past = true, out.clear();
        else if (past && head >> 24 == 12 && (at & 0x1FFFFF) < from && from - (at & 0x1FFFFF) <= 1100 * kPiece
                 && psx_mod_read_byte(at + 7) == 0x3C && (psx_mod_read_half(at + 26) & 0x180) == 0x80)
            out.push_back({at, {corner(at + 8), corner(at + 20), corner(at + 44), corner(at + 32)}});
        if ((head & 0xFFFFFF) == 0xFFFFFF) return out;
        list = head;
    }
    return {};
}

/* The copies are kept in the console's memory, just as LoadImage wants them. So a saved state, which brings back video memory
 * too, also brings back what is known about them: the row of the game's colours, and whether the copy is in video memory
 * and has to be sent, again perhaps. */
constexpr uint32_t copy_at(int slot) { return kFree + 0x208 * (uint32_t)slot; }
constexpr uint32_t about(int slot) { return kFree + 0x208 * kRows + 4 * (uint32_t)slot; }
enum { ROW = 0, THERE = 2, LATE = 3 };

void forget(void) {
    for (int slot = 0; slot < kRows; slot++)
        if (psx_mod_read_word(about(slot))) psx_mod_write_word(about(slot), 0);
}

/* The game's colours of a row, marked as see-through, 0 stays a hole. True when the copy was not like that. */
bool refresh(int slot, int row) {
    const uint32_t from = kColours + 0x200u * (uint32_t)(row >= (int)kSecondRow ? row - (int)kSecondRow + 16 : row - (int)kFirstRow);
    bool news = false;
    for (uint32_t i = 0; i < 256; i++) {
        const uint16_t colour = psx_mod_read_half(from + 2 * i), want = colour ? colour | 0x8000 : 0;
        if (psx_mod_read_half(copy_at(slot) + 8 + 2 * i) == want) continue;
        psx_mod_write_half(copy_at(slot) + 8 + 2 * i, want);
        news = true;
    }
    return news;
}

/* The copy of a row, or -1 while it is not in video memory yet. used: the copies this picture needs. */
int copy_of(int row, bool (&used)[kRows]) {
    int slot = 0;
    while (slot < kRows && psx_mod_read_half(about(slot) + ROW) != row) slot++;
    if (slot == kRows) {
        for (slot = 0; slot < kRows && (used[slot] || psx_mod_read_byte(about(slot) + LATE)); slot++) {}
        if (slot == kRows) return -1;
        psx_mod_write_word(about(slot), (uint32_t)row);
    }
    if (!used[slot]) {
        used[slot] = true;
        if (refresh(slot, row) || !psx_mod_read_byte(about(slot) + THERE)) psx_mod_write_byte(about(slot) + LATE, 1);
    }
    return psx_mod_read_byte(about(slot) + THERE) ? slot : -1;
}

}  // namespace

bool bof4_walls_wanted(void) { return wanted() || s_open > 0; }

void bof4_walls_person(uint32_t record, uint32_t first, uint32_t end) {
    if (record == kParty + kMember * psx_mod_read_byte(kLeader) + kShown && end > first && end - first < 0x4000) s_from = first, s_to = end;
}

/* The game begins its next step: the picture before is on its way. */
void bof4_walls_step(CPUState *cpu) {
    if (!bof4_walls_wanted()) return;
    for (int slot = 0; slot < kRows; slot++) {
        if (!psx_mod_read_byte(about(slot) + LATE)) continue;
        const uint16_t where[] = {0, (uint16_t)(kRow + slot), 256, 1};
        for (uint32_t i = 0; i < 4; i++) psx_mod_write_half(copy_at(slot) + 2 * i, where[i]);
        psx_mod_call_guest(cpu, kLoadImage, cpu->gpr[31], copy_at(slot), copy_at(slot) + 8, 0, 0);
        psx_mod_write_byte(about(slot) + LATE, 0);
        psx_mod_write_byte(about(slot) + THERE, 1);
    }
}

/* The list is finished and about to be drawn. */
void bof4_walls_send(CPUState *cpu, uint32_t list) {
    const uint32_t from = s_from, to = s_to;
    const int mode = psx_mod_read_half(kMode);
    if (!from || !bof4_walls_wanted() || mode != FIELD && mode != MESSAGE && mode != TURNING) {
        s_from = s_to = 0;
        s_open = 0;
        s_hidden = false;
        forget();
        return;
    }
    std::vector<Piece> pieces = in_front(list);
    s_from = s_to = 0;
    double left = 1e9, right = -1e9, top = 1e9, bottom = -1e9;
    for (uint32_t at = from; at + 40 <= to; at += 4 * (1 + (psx_mod_read_word(at) >> 24))) {
        if ((psx_mod_read_byte(at + 7) & 0xFC) != 0x2C) continue;            /* a picture with four corners */
        for (uint32_t i = 8; i <= 32; i += 8) {
            const Point p = corner(at + i);
            left = std::min(left, p.x), right = std::max(right, p.x), top = std::min(top, p.y), bottom = std::max(bottom, p.y);
        }
    }
    if (left >= right || top >= bottom) return;
    int hidden = 0;
    for (int i = 0; i < 18; i++) {                     /* 18 places on the body */
        const Point p = {left + (right - left) * (0.35 + 0.15 * (i % 3)), top + (bottom - top) * (0.15 + 0.14 * (i / 3))};
        hidden += std::any_of(pieces.begin(), pieces.end(), [p](const Piece &piece) { return covers(piece, p); });
    }
    s_hidden = wanted() && hidden >= (s_hidden ? 4 : 9);
    s_open = std::clamp(s_open + (s_hidden ? 0.125 : -0.125), 0.0, 1.0);
    if (s_open <= 0) return;

    /* What is in front of the leader on their own ground, or lower, is lower in the picture than their feet. */
    const Point middle = {(left + right) / 2, (top + bottom) / 2};
    bool used[kRows] = {};
    for (const Piece &piece : pieces) {
        const double height = (piece.corner[0].y + piece.corner[1].y + piece.corner[2].y + piece.corner[3].y) / 4;
        if (height > bottom - 2 || distance(piece, middle) > kWide * s_open) continue;
        const int row = psx_mod_read_half(piece.at + 14) >> 6;
        if ((row < (int)kFirstRow || row >= (int)kFirstRow + 16) && (row < (int)kSecondRow || row >= (int)kSecondRow + 16)) continue;
        const int slot = copy_of(row, used);
        if (slot < 0) continue;
        psx_mod_write_byte(piece.at + 7, 0x3E);
        psx_mod_write_half(piece.at + 14, (uint16_t)((kRow + slot) << 6));
        psx_mod_write_half(piece.at + 26, (uint16_t)(psx_mod_read_half(piece.at + 26) & ~0x60));      /* half of each */
    }
}
