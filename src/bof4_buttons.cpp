/* Which buttons choose and go back, and what ends the opening.
 *
 * Three buttons trade places before the game looks at the controller, and their signs trade places in video memory. The game
 * never writes a button's name: it always shows the sign out of its font, and the world map has a few of its own. So
 * whatever a page of help says stays true. The signs are told apart by their colours, which also puts them right after a
 * saved state that was made with other buttons.
 *
 * The logo listens to START, the movie after it to three buttons. Here every button ends both, or they end by themselves
 * when the player wants that. */
#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>

#include "bof4_mouse.h"
#include "bof4_music.h"
#include "bof4_options.h"
#include "bof4_touch.h"
#include "bof4_voice.h"
#include "cdrom.h"
#include "cpu_state.h"
#include "func_override.h"
#include "gpu.h"
#include "mod_plugins.h"
#include "psx_cycles.h"

namespace {

constexpr uint32_t kPadRead = 0x8013AFA4, kButtons = 3;               /* (, controller): what it sent, a 0 for every pressed button */
constexpr uint32_t kFile = 0x8011C998, kLogo = 571, kTitle = 572;      /* the file that was loaded last; the title brings the movie with it */
constexpr uint32_t kMovieBegins = 0x801CCEA0;                          /* waits for the first picture of a movie; begins like the next */
constexpr uint32_t kMovie = 0x801CCFE0, kMovieOver = 0x801CF29C, kPressed = 0x80116D3A;       /* one picture of a movie; 1 when that was the last; the buttons just pressed */
constexpr uint32_t kMovieIs[] = {0x27BDFFD8, 0x24040001, 0x00002821, 0x3C06801D};
constexpr uint16_t START = 1 << 3, STICKS = 3 << 1;
constexpr uint32_t kMap = 0x8011C944, kWorld = 0x805;
constexpr uint32_t kLoadImage = 0x8016BBBC, kFree = 0x8001D640, kSlot = 0x60;      /* (rectangle, picture); behind what bof4_walls.cpp needs */
constexpr int kSlots = 4;
enum Sign { CIRCLE, CROSS, TRIANGLE, NONE };
constexpr uint8_t kBit[] = {0x20, 0x40, 0x10};

/* What the game takes a button for: kPlays[wish][the button that is pressed]. */
constexpr Sign kPlays[3][3] = {
    {CIRCLE, CROSS, TRIANGLE},
    {TRIANGLE, CROSS, CIRCLE},                         /* cross yes, circle back */
    {CROSS, TRIANGLE, CIRCLE},                         /* circle yes, cross back */
};

int wish(void) {
    static unsigned seen = ~0u;
    static int choice;
    if (seen != bof4_options_generation) {
        seen = bof4_options_generation;
        choice = std::clamp(bof4_option_index("game.buttons"), 0, 2);
    }
    return choice;
}

Sign shown_for(Sign sign) {
    for (int i = 0; i < 3; i++) if (kPlays[wish()][i] == sign) return (Sign)i;
    return sign;
}

bool skip(void) {
    static unsigned seen = ~0u;
    static bool chosen;
    if (seen != bof4_options_generation) seen = bof4_options_generation, chosen = bof4_option_index("comfort.opening") == 1;
    return chosen;
}

/* The button for the logo, when there is something to press. */
uint16_t logo(uint32_t at, uint16_t touch) {
    static bool was = true;                            /* a button still down from starting the program does not count */
    static int turn = 0;
    if (psx_mod_read_half(kFile) != kLogo) { was = true; return 0; }
    if (skip()) return ++turn & 4 ? START : 0;
    const bool now = (uint16_t)~(psx_mod_read_byte(at - 1) | psx_mod_read_byte(at) << 8 | STICKS) || touch || bof4_mouse_click(), begins = now && !was;
    was = now;
    return begins ? START : 0;
}

/* For every picture of a movie the game asks the drive how it is, and wipes away what the drive has just said before it asks. The toolkit
 * holds the word of a sector back for 5000 cycles, so one picture in fifty lost a sector: it was never shown, and the one before it turned
 * black. The same happens to a sector that comes with the answer, 22000 to 30000 cycles after the game asked. So the game asks a
 * little later (a third of a millisecond at most) when a sector would fall into one of these two. */
void ask_between_sectors() {
    constexpr uint32_t DRIVE = 1u << 2, WORD = 5000, ANSWER = 21000, HEARD = 33000;
    const uint32_t left = cdrom_cycles_to_irq(DRIVE);
    if (left > ANSWER && left < HEARD) psx_advance_cycles(left - ANSWER);
    for (int i = 0; i < 2; i++) {                      /* the sector; its word */
        const uint32_t soon = cdrom_cycles_to_irq(DRIVE);
        if (!soon || soon > WORD) return;
        psx_advance_cycles(soon);
    }
}

/* The first picture is copied to video memory before the screen changes to a movie's colours. The toolkit shows only what was copied after
 * that and paints the rest black, for four blanks. One column of the picture, copied onto itself, makes it count. */
void count_first_picture() {
    constexpr uint32_t COLUMN = 479, ROWS = 240;       /* the last one: 320 pixels of three bytes */
    GpuDisplayInfo shown;
    gpu_get_display_info(&shown);
    gpu_write_gp0(0xA0000000);
    gpu_write_gp0(shown.display_y << 16 | COLUMN);
    gpu_write_gp0(ROWS << 16 | 1);
    for (uint32_t y = 0; y < ROWS; y += 2)
        gpu_write_gp0(gpu_vram_peek(COLUMN, (int)(shown.display_y + y)) | (uint32_t)gpu_vram_peek(COLUMN, (int)(shown.display_y + y + 1)) << 16);
}

bool s_first;                                          /* the first picture of a movie is next */

int movie_begins(CPUState *) {
    ask_between_sectors();
    s_first = true;
    return 0;
}

int movie(CPUState *) {
    ask_between_sectors();
    if (s_first && gpu_display_is_depth24()) count_first_picture();
    s_first = false;
    psx_mod_set_guest_cycle_scale_gate(0);             /* it counts how long the disc takes: at the console's own speed, whatever came before it */
    if (psx_mod_read_half(kFile) == kTitle && (skip() || psx_mod_read_half(kPressed))) psx_mod_write_word(kMovieOver, 1);
    return 0;
}

int pad_read(CPUState *cpu) {
    const uint32_t at = cpu->gpr[5] + kButtons;
    const uint16_t touch = cpu->gpr[4] ? 0 : bof4_touch_pad();
    if (bof4_jukebox_waits()) {                        /* a song is on its way: no door and no fight until it is there */
        const uint8_t was[] = {psx_mod_read_byte(at - 1), psx_mod_read_byte(at)};
        for (const uint32_t i : {0u, 1u}) psx_mod_write_byte(at - i, 0xFF);
        func_override_call_original(cpu);
        for (const uint32_t i : {0u, 1u}) psx_mod_write_byte(at - i, was[1 - i]);
        return 1;
    }
    if (!cpu->gpr[4])                                  /* the first controller */
        if (const uint16_t play = bof4_minigames_press(cpu); const uint16_t press = play ? play : logo(at, touch)) {      /* a small game that plays itself; the names are the game's own */
            const uint8_t was[] = {psx_mod_read_byte(at - 1), psx_mod_read_byte(at)};
            psx_mod_write_byte(at - 1, (uint8_t)~press);
            psx_mod_write_byte(at, (uint8_t)~(press >> 8));
            func_override_call_original(cpu);
            if (psx_mod_read_half(0x8011C944) == 0x81F) return 1;    /* on the mast the game reads these two again, for the direction */
            psx_mod_write_byte(at - 1, was[0]);
            psx_mod_write_byte(at, was[1]);
            return 1;
        }
    const uint16_t mouse = cpu->gpr[4] ? 0 : bof4_mouse_press() | touch;
    if (!wish() && !mouse) return 0;
    const uint8_t sent = psx_mod_read_byte(at), first = psx_mod_read_byte(at - 1);
    uint8_t taken = sent | 0x70;
    for (int i = 0; i < 3; i++) if (!(sent & kBit[i])) taken &= (uint8_t)~kBit[kPlays[wish()][i]];
    psx_mod_write_byte(at, taken & ~mouse);            /* the mouse presses what the game means, whichever button that is */
    psx_mod_write_byte(at - 1, first & ~(mouse >> 8));
    func_override_call_original(cpu);
    psx_mod_write_byte(at, sent & ~mouse);             /* walking reads these two again; the console fills them anew with the next picture */
    psx_mod_write_byte(at - 1, first & ~(mouse >> 8));
    return 1;
}

/* A sign is a small picture; W words of video memory wide. */
template <int W, int H> using Picture = std::array<uint16_t, W * H>;

template <int W, int H> Picture<W, H> look(int x, int y) {
    Picture<W, H> p;
    for (int i = 0; i < H; i++) std::memcpy(&p[W * i], gpu_get_vram() + (y + i) * 1024 + x, W * 2);
    return p;
}

template <int W, int H> void put(CPUState *cpu, int slot, int x, int y, const Picture<W, H> &p) {
    static_assert(8 + 2 * W * H <= kSlot);
    const uint32_t at = kFree + kSlot * (uint32_t)slot;
    const uint16_t where[] = {(uint16_t)x, (uint16_t)y, W, H};
    for (uint32_t i = 0; i < 4; i++) psx_mod_write_half(at + 2 * i, where[i]);
    for (uint32_t i = 0; i < W * H; i++) psx_mod_write_half(at + 8 + 2 * i, p[i]);
    psx_mod_call_guest(cpu, kLoadImage, cpu->gpr[31], at, at + 8, 0, 0);
}

/* The font: circle, cross, triangle and square in a row, 16 colours. */
using Letter = Picture<3, 11>;
constexpr int kFontX = 1002, kFontY = 182;

Sign letter(const Letter &p) {
    unsigned used = 0;
    for (const uint16_t w : p) for (int i = 0; i < 16; i += 4) used |= 1u << (w >> i & 15);
    switch (used & ~0x1Fu) {                           /* the first five are the plate below them */
        case 0x060: return CIRCLE;
        case 0x800: return CROSS;
        case 0x180: return TRIANGLE;
    }
    return NONE;
}

bool font(CPUState *cpu) {                             /* did it have to be put right? */
    Letter now[3];
    int at[3] = {-1, -1, -1};
    for (int i = 0; i < 3; i++) {
        now[i] = look<3, 11>(kFontX + 3 * i, kFontY);
        const Sign sign = letter(now[i]);
        if (sign == NONE || at[sign] >= 0) return false;
        at[sign] = i;
    }
    bool any = false;
    for (int i = 0; i < 3; i++) if (const int from = at[shown_for((Sign)i)]; from != i) put<3, 11>(cpu, i, kFontX + 3 * i, kFontY, now[from]), any = true;
    return any;
}

/* The world map's help, 256 colours. Half of it is there twice, bright and dark. */
using Mark = Picture<5, 8>;
struct Place { int x, y; Sign sign; bool dark; };
constexpr Place kPlaces[] = {
    {643, 119, TRIANGLE, false}, {643, 149, CROSS, false}, {703, 215, TRIANGLE, false}, {739, 215, CIRCLE, false},
    {647, 172, TRIANGLE, false}, {643, 103, TRIANGLE, true}, {643, 133, CROSS, true},
};

struct Seen { Sign sign; bool dark; };

Seen mark(const Mark &p) {
    unsigned used = 0;
    for (const uint16_t w : p) for (const int c : {w & 255, w >> 8}) {
        if (c < 16 || c > 28) return {NONE, false};
        used |= 1u << (c - 16);
    }
    switch (used & ~0x102u) {                          /* 17 is their shadow, 24 what they lie on */
        case 0x0011: return {CIRCLE, false};
        case 0x0004: return {CROSS, false};
        case 0x0028: return {TRIANGLE, false};
        case 0x0800: return {CIRCLE, true};
        case 0x1000: return {CROSS, true};
        case 0x0600: return {TRIANGLE, true};
    }
    return {NONE, false};
}

Mark darker(Mark p) {
    static constexpr uint8_t dark[] = {27, 17, 28, 25, 27, 26};                 /* for 16 to 21 */
    for (uint16_t &w : p) {
        int low = w & 255, high = w >> 8;
        if (low < 22) low = dark[low - 16];
        if (high < 22) high = dark[high - 16];
        w = (uint16_t)(low | high << 8);
    }
    return p;
}

void world(CPUState *cpu) {
    static Mark bright[3];
    static bool have[3];
    Seen seen[std::size(kPlaces)];
    int i = 0, slot = 0;
    for (const Place &p : kPlaces) {
        const Mark now = look<5, 8>(p.x, p.y);
        seen[i] = mark(now);
        if (seen[i].sign == NONE) return;              /* another picture is there */
        if (!seen[i].dark) bright[seen[i].sign] = now, have[seen[i].sign] = true;
        i++;
    }
    i = 0;
    for (const Place &p : kPlaces) {
        const Sign sign = shown_for(p.sign);
        const Seen is = seen[i++];
        if (is.sign == sign && is.dark == p.dark || !have[sign] || slot == kSlots) continue;       /* the rest in the next step */
        put<5, 8>(cpu, slot++, p.x, p.y, p.dark ? darker(bright[sign]) : bright[sign]);
    }
}

struct Register {
    Register() {
        func_override_add("bof4.buttons", kPadRead, pad_read, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.buttons.movie_begins", kMovieBegins, movie_begins, kMovieIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.buttons.movie", kMovie, movie, kMovieIs, 4, FO_CREDIT_SELF);
    }
} s_register;

}  // namespace

const char *bof4_button_name(int sign) {
    static const char *const names[] = {"circle", "cross", "triangle", "square"};
    return names[sign < 3 ? (int)shown_for((Sign)sign) : 3];
}

void bof4_buttons_step(CPUState *cpu) {
    if (!font(cpu) && psx_mod_read_half(kMap) == kWorld) world(cpu);
}
