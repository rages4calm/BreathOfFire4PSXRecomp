/* The mouse in the game itself.
 *
 * Every list of the game, in menus, shops, the camp, battles and small games, puts the same frame around the chosen line. So
 * there is no list of screens here: the frame is watched, and the direction buttons are pressed for the player until it is
 * where the pointer is. A click is then the game's own yes, a right click its back. The commands of a battle and whom they are
 * for have no frame; there the game's numbers say what is chosen and where everybody stands. On a map, holding the left button
 * walks towards the pointer, and the wheel turns the camera. All of it goes in where the game reads its controller, so the game
 * cannot tell the difference. */
#include "bof4_where.h"
#include "bof4_mouse.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

#include "bof4_options.h"
#include "cpu_state.h"
#include "func_override.h"
#include "host_overlay.h"
#include "mod_plugins.h"
#include "psx_sdl.h"

namespace {

constexpr uint32_t kFrame = us(0x80151F54);                /* (x, y, width, height, shade): the frame around the chosen line */
constexpr uint32_t kPortrait = us(0x801E6D7C), kPortraitIs[] = {code(0x801E6D7C, 0, 0x27BDFFD8), code(0x801E6D7C, 1, 0xAFB20018), code(0x801E6D7C, 2, 0x00009021), code(0x801E6D7C, 3, 0xAFB40020)};      /* the one around somebody of the party; it comes with each menu */
constexpr uint32_t kWindow = us(0x8011DE24);               /* what is being drawn: +6 width, +7 height, +8 and +10 where */
constexpr uint32_t kCardPart = us(0x8011BF9C), kWhichCard = us(0x8011BFB1), kWhichFile = us(0x8011BFB2);     /* 1, 1 choosing a card; 3, 0 choosing a file */
constexpr uint32_t kFile = us(0x8011C998), kTitle = 572;    /* the file that was loaded last; the title with its movie */
constexpr uint32_t kTitlePart = us(0x801148D0), kTitleStep = us(0x801148D2), kTitleLine = us(0x801148E6);      /* 2 the movie, 1 the title; 1 "press start", 2 the menu; 0 new game, 1 load game, 80 option */
constexpr uint32_t kMode = us(0x80114850), kMap = us(0x8011C944), kWorld = 0x805, kButtons = us(0x80116D84);                  /* the last: which button does what */
constexpr uint32_t kBattle = us(0x8011DED4), kStep = kBattle + 6, kCard = kBattle + 0xE, kCommand = kBattle + 0xF, kAim = us(0x8011E02C);      /* what is chosen now; whose turn to be told; which command; a record whose byte 4 says who is aimed at */
constexpr uint32_t kEnemies = us(0x801C6EC0), kEnemy = 0x1C8, kParty = us(0x801C79B8), kMember = 0x1A4;
constexpr uint32_t kLeader = us(0x801172AF), kObjects = us(0x80116FB0), kObject = 0xFC, kX = 0x58, kY = 0x5A;             /* where somebody's feet are on the screen, on a map as in a battle */
enum { FIELD = 2, BATTLE = 5, COMMANDS = 1, TARGET = 2, DATA = 3 };        /* the last three: kStep */
enum Does { YES, BACK, ACT, MENU, DASH, TURN_LEFT, TURN_RIGHT };          /* one that turns the camera brings up the second page of commands, as long as it is down */
enum : uint16_t { FOES = kJapan ? 1 << 4 : 1 << 7, START = 1 << 11, UP = 1 << 12, RIGHT = 1 << 13, DOWN = 1 << 14, LEFT = 1 << 15 };
constexpr int kFresh = 2;                              /* this many looks at the controller after it was drawn, a thing is still there */

struct Watch {
    const char *id;
    int value = 0;
    unsigned seen = ~0u;
    int now() {
        if (seen != bof4_options_generation) { seen = bof4_options_generation; value = bof4_option_index(id); }
        return value;
    }
};
Watch s_mouse{"game.mouse"}, s_run{"comfort.run"};
#if defined(__ANDROID__)
bool mouse_on() { return true; }                       /* a finger on the picture; TouchOverlay.java decides whether it gets here */
#else
bool mouse_on() { return s_mouse.now() != 0; }
#endif

struct Line { int x = 0, y = 0, w = 0, h = 0; uint32_t from = 0; int age = 99, rank = 0; } s_line;
struct Pointer { float x = 0, y = 0; bool left = false, right = false, there = false; } s_test;
bool s_testing = false, s_spent = false;
int s_wheel = 0;
uint16_t s_last = 0;                                   /* what it pressed, for tests */
Uint64 s_clicked = 0;                                  /* a quick click is over before the game looks */
std::map<uint32_t, bool> s_columns;                    /* lists where left and right move the frame */

int byte(uint32_t at) { return psx_mod_read_byte(at); }
int half(uint32_t at) { return (int16_t)psx_mod_read_half(at); }
uint16_t button(Does what) { return psx_mod_read_half(kButtons + 2 * what); }

/* Several may be drawn: a line further back stays chosen, in a darker shade, while somebody is picked for it. */
void drawn(const Line &line) { if (s_line.age || line.rank >= s_line.rank) s_line = line; }
int frame(CPUState *cpu) {
    drawn({(int16_t)cpu->gpr[4], (int16_t)cpu->gpr[5], (int)(cpu->gpr[6] & 0xFFFF), (int)(cpu->gpr[7] & 0xFF), cpu->gpr[31], 0, byte(cpu->gpr[29] + 0x10) ? 0 : 1});
    return 0;
}
int portrait(CPUState *cpu) {
    const uint32_t at = psx_mod_read_word(kWindow);
    if (byte(kCardPart) == 3) return 0;                /* round a file: memory_card() knows those, and the question about it has a frame too */
    s_columns[cpu->gpr[31]] = true;
    drawn({half(at + 8), half(at + 10), byte(at + 6), byte(at + 7), cpu->gpr[31], 0, 2});
    return 0;
}

/* The pointer in the game's own 320 x 240 picture; in a wide picture x goes on past both sides. */
Pointer unspent(Pointer p) {
    s_spent = s_spent && (p.left || p.right);
    if (s_spent) p.left = p.right = false;
    return p;
}
Pointer pointer() {
    if (s_testing) return unspent(s_test);
    Pointer p;
    const bool clicked = s_clicked && SDL_GetTicks() - s_clicked < 250;
    s_clicked = 0;
    SDL_Window *window = SDL_GetMouseFocus();
    PsxHostPicture at;
    if (!window || SDL_GetKeyboardFocus() != window || !psx_host_picture(&at) || at.w < 1 || at.h < 1) return p;
#if defined(PSX_SDL3)
    float mx = 0, my = 0;
#else
    int mx = 0, my = 0;
#endif
    const uint32_t buttons = SDL_GetMouseState(&mx, &my);
    p.x = at.column + (mx - at.x) / at.w * at.columns;
    p.y = at.line + (my - at.y) / at.h * at.lines;
    p.left = clicked || buttons & SDL_BUTTON(SDL_BUTTON_LEFT);
    p.right = buttons & SDL_BUTTON(SDL_BUTTON_RIGHT);
    p.there = true;
    return unspent(p);
}

float outside(float v, int from, int size) { return v < from ? v - from : v > from + size ? v - (from + size) : 0; }

/* Every press is one step of the game long; then the game gets two to answer it. */
int s_wait = 0;
uint16_t press(uint16_t what) { s_wait = 2; return what; }

/* Moving the frame: one press, a look at what it did, the next press. */
struct Chase {
    bool on = false, sideways = false;                 /* sideways: a click may try left and right in a list where nobody knows yet what they do */
    int stage = 0, tries = 0;                          /* 0 up and down, 1 left and right */
    uint16_t pressed = 0;
    int x = 0, y = 0;
} s_chase;
bool amount() { return s_line.w == 24 && s_line.h == 16; }     /* "how many": left and right change it by one, up and down by ten */
bool setting() { return s_line.x == 99 && s_line.w == 67; }    /* a row of the settings; its values are to the right, left and right change them */
uint16_t opposite(uint16_t way) { return way == UP ? DOWN : way == DOWN ? UP : way == LEFT ? RIGHT : LEFT; }

uint16_t chase(const Pointer &p) {
    Chase &c = s_chase;
    if (!c.on) return 0;
    if (++c.tries > 40) { c.on = false; return 0; }
    const auto go = [&c](uint16_t way) { c.pressed = way; c.x = s_line.x; c.y = s_line.y; return press(way); };
    const auto undo = [&c]() { const uint16_t back = opposite(c.pressed); c.pressed = 0; return press(back); };
    if (c.stage == 0) {
        const float off = outside(p.y, s_line.y, s_line.h);
        if (c.pressed) {
            const float before = outside(p.y, c.y, s_line.h);
            if (s_line.y == c.y) { c.stage = 1; c.pressed = 0; }                 /* the end of the list */
            else if (std::fabs(off) >= std::fabs(before)) { c.stage = 1; return undo(); }      /* past it, or round to the other end */
        }
        if (c.stage == 0) {
            if (std::fabs(off) > 3) return go(off > 0 ? DOWN : UP);
            c.stage = 1; c.pressed = 0;
        }
    }
    const auto known = s_columns.find(s_line.from);
    const float off = outside(p.x, s_line.x, s_line.w);
    if (c.pressed) {
        const bool moved = s_line.x != c.x;
        if (known == s_columns.end()) s_columns[s_line.from] = moved;
        if (!moved || std::fabs(off) >= std::fabs(outside(p.x, c.x, s_line.w))) { c.on = false; return undo(); }       /* it may have turned a page instead */
    }
    if (std::fabs(off) > 3 && (known == s_columns.end() ? c.sideways : known->second)) return go(off > 0 ? RIGHT : LEFT);
    c.on = false;
    return 0;
}

/* The commands of a battle, and whom one is for. Four of them, two more on a page that opens to the right; the list of
 * enemies at the top; below, a card for everybody of the party, whose turn it is to be told. */
constexpr float kListX = 132, kListY = 104, kListW = 56, kSecondX = 192, kLineH = 16, kCards = 184, kCardW = 48;
bool second_page(const Pointer &p) {                   /* on its tab, or once it is open on the page itself */
    const bool open = byte(kCommand) >= 4;
    if (p.y >= kListY - 14 && p.y < kListY) return p.x >= 166 && p.x < (open ? kSecondX + 60 : 192);
    return open && p.y >= kListY && p.y < kListY + 36 && p.x >= kSecondX - 6 && p.x < kSecondX + 60;
}
struct Answer { uint16_t buttons = 0; bool ready = false, later = false; };
int s_tries = 0;
Answer told(const Pointer &p, bool clicked) {
    Answer a;
    const auto step = [&a](bool there, uint16_t way) {
        if (there) a.ready = true;
        else if (++s_tries <= 14) a.buttons = press(way);
    };
    if (byte(kStep) == COMMANDS) {
        const int now = byte(kCommand), line = (int)std::floor((p.y - kListY) / kLineH), first = now >= 4 ? 4 : 0;
        const float x = p.x - (first ? kSecondX : kListX);
        if (first && !second_page(p)) { a.later = true; return a; }      /* it is about to close */
        if (line >= 0 && line < (first ? 2 : 4) && x >= 0 && x < kListW) { step(first + line == now, first + line > now ? DOWN : UP); return a; }
        if (!clicked || first) return a;               /* the others do something at once */
        int people = 0, foes = 0;
        for (uint32_t i = 0; i < 6; ++i) { people += byte(kParty + i * kMember) & 1; foes += byte(kEnemies + i * kEnemy) & 1; }
        const int card = (int)std::floor((p.x - (160 - kCardW / 2 * (float)people)) / kCardW);
        if (p.y >= kCards && card >= 0 && card < people) { if (card != byte(kCard)) step(false, card > byte(kCard) ? RIGHT : LEFT); }
        else if (p.x >= 214 && p.x < 304 && p.y >= 14 && p.y < 24 + 12 * foes && !s_tries++) a.buttons = press(FOES);
        return a;
    }
    const int now = byte(psx_mod_read_word(kAim) + 4);
    int wish = -1;
    float best = 48;
    for (int i = 0; i < 12; ++i) {                     /* the party, then the enemies: so the game counts them */
        const uint32_t at = i < 6 ? kParty + (uint32_t)i * kMember : kEnemies + (uint32_t)(i - 6) * kEnemy;
        if (!(byte(at) & 1)) continue;
        const float dx = p.x - half(at + kX), dy = p.y - (half(at + kY) - 14), far = std::sqrt(dx * dx + dy * dy);
        if (far < best) { best = far; wish = i; }
    }
    if (wish < 0) return a;
    if (now & 0x40) step(true, 0);                     /* all of them */
    else if ((wish < 6) != (now < 6)) step(false, wish < 6 ? DOWN : UP);
    else step(wish == now, wish > now ? RIGHT : LEFT);
    return a;
}

/* The memory cards, for loading and saving: first the two cards, then the fifteen files of one, in five rows of three. */
bool choosing_card() { return byte(kCardPart) == 1 && byte(kCardPart + 1) == 1; }
bool choosing_file() { return byte(kCardPart) == 3 && byte(kCardPart + 1) == 0; }
Answer memory_card(const Pointer &p) {
    Answer a;
    const auto step = [&a](int now, int wish, uint16_t less, uint16_t more) {
        if (now == wish) return true;
        if (++s_tries <= 8) a.buttons = press(wish < now ? less : more);
        return false;
    };
    if (choosing_card()) {
        const int card = (int)std::floor((p.y - 108) / 35);
        if (p.x >= 122 && p.x < 198 && card >= 0 && card < 2 && p.y - 108 - 35 * card < 26) a.ready = step(byte(kWhichCard), card, UP, DOWN);
        return a;
    }
    const int column = (int)std::floor((p.x - 22) / 20), row = (int)std::floor((p.y - 84 - 4 * column) / 20), now = byte(kWhichFile);
    if (column >= 0 && column < 3 && row >= 0 && row < 5) a.ready = step(now % 3, column, LEFT, RIGHT) && step(now / 3, row, UP, DOWN);
    return a;
}

/* The title: each of its three lines has a direction of its own. */
uint16_t title_line(const Pointer &p) {
    if (p.y >= 170 && p.y < 186) return p.x >= 64 && p.x < 148 ? LEFT : p.x >= 166 && p.x < 256 ? RIGHT : 0;
    return p.y >= 186 && p.y < 202 && p.x >= 128 && p.x < 190 ? DOWN : 0;
}

/* Towards the pointer, seen from the leader; far away is running. The ground is seen from above at a slant. */
uint16_t walk(const Pointer &p) {
    const uint32_t leader = kObjects + kObject * (uint32_t)std::min(byte(kLeader), 7);
    const float dx = p.x - half(leader + kX), dy = (p.y - half(leader + kY)) * 1.4f, far = std::sqrt(dx * dx + dy * dy);
    if (far < 12) return 0;
    uint16_t buttons = 0;
    if (half(kMap) == kWorld) return std::fabs(dx) > std::fabs(dy) ? (dx > 0 ? RIGHT : LEFT) : (dy > 0 ? DOWN : UP);
    if (std::fabs(dx) > far * 0.38f) buttons |= dx > 0 ? RIGHT : LEFT;
    if (std::fabs(dy) > far * 0.38f) buttons |= dy > 0 ? DOWN : UP;
    if ((far > 60) != (s_run.now() != 0)) buttons |= button(DASH);
    return buttons;
}

void show_pointer(bool on) {
#if defined(PSX_SDL3)
    if (on) SDL_ShowCursor(); else SDL_HideCursor();
#else
    SDL_ShowCursor(on ? SDL_ENABLE : SDL_DISABLE);
#endif
}

uint16_t mouse() {
    static Pointer was;
    static int held = 0, shown = 0;
    static Does click = MENU;                          /* MENU: nothing is waiting */
    if (s_line.age < 99) ++s_line.age;
    if (s_spent) { was.left = was.right = false; held = 0; click = MENU; }
    const Pointer p = pointer();
    if (!p.there) { was = p; held = 0; click = MENU; s_wheel = 0; return 0; }
    const bool moved = std::fabs(p.x - was.x) + std::fabs(p.y - was.y) > 0.6f, down = p.left && !was.left, up = !p.left && was.left, right = p.right && !was.right;
    was = p;
    if (!s_testing) {
        if (moved) { if (!shown) show_pointer(true); shown = 90; }
        else if (shown && !--shown) show_pointer(false);
    }
    static int before = -1;
    const int mode = half(kMode);
    if (mode != before) { before = mode; s_line.age = 99; }                /* what the last screen had chosen says nothing here */
    const bool line = s_line.age <= kFresh, battle = !line && mode == BATTLE && byte(kBattle) == 1 && byte(kStep) >= COMMANDS && byte(kStep) <= DATA, map = !line && mode == FIELD;
    const uint16_t second = battle && byte(kStep) == COMMANDS && second_page(p) ? button(TURN_LEFT) : 0;
    held = p.left ? held + 1 : 0;
    if (moved) { s_chase = Chase{}; s_chase.on = true; s_tries = 0; }
    if (map) {
        if (up && held == 0 && click == MENU) click = YES;
        if (held > 6) { click = BACK; return walk(p); }     /* the button coming up then is no click */
        if (click == BACK && !p.left) click = MENU;
        if (p.left) return 0;
    } else if (down) { click = YES; s_chase = Chase{}; s_chase.on = s_chase.sideways = true; s_tries = 0; }
    if (right) { click = MENU; s_wheel = 0; return press(button(map ? MENU : BACK)); }
    if (s_wait > 0) { --s_wait; return second; }
    if (s_wheel && (map || line)) {
        const bool more = s_wheel > 0;
        s_wheel += more ? -1 : 1; s_chase.on = false;
        return press(map ? button(more ? TURN_LEFT : TURN_RIGHT) : amount() ? (more ? RIGHT : LEFT) : more ? UP : DOWN);
    }
    s_wheel = 0;
    if (choosing_card() || choosing_file()) {
        if (click != YES && !s_chase.on) return 0;
        const Answer a = memory_card(p);
        if (a.buttons) return a.buttons;
        s_chase.on = false;
        if (click != YES) return 0;
        click = MENU;
        return a.ready ? press(button(YES)) : 0;
    }
    if (line) {
        if (setting()) s_chase.sideways = false;
        if (amount()) s_chase.on = false;
        else if (const uint16_t way = chase(p)) return way;
        if (click != YES || s_chase.on) return 0;
        click = MENU;
        if (setting() && p.x > 170) return std::fabs(outside(p.y, s_line.y, s_line.h)) <= 4 ? press(p.x < 236 ? LEFT : RIGHT) : 0;
        return std::fabs(outside(p.y, s_line.y, s_line.h)) <= 4 && std::fabs(outside(p.x, s_line.x, s_line.w)) <= 8 ? press(button(YES)) : 0;
    }
    if (battle) {
        if (click != YES && !s_chase.on) return second;
        const Answer a = told(p, click == YES);
        if (a.buttons || a.later) return a.buttons | second;
        s_chase.on = false;
        if (click != YES) return second;
        click = MENU;
        return (a.ready && byte(kStep) != DATA ? press(button(YES)) : 0) | second;
    }
    if (!mode && !line && half(kFile) == kTitle && byte(kTitleStep) < 3) {
        if (byte(kTitleStep) != 2 || byte(kTitlePart) != 1) {          /* the movie, "press start" */
            if (click != YES) return 0;
            click = MENU;
            return press(START);
        }
        const uint16_t wish = title_line(p);
        const int now = byte(kTitleLine);
        if (wish && s_chase.on && wish != (now == 0 ? LEFT : now == 1 ? RIGHT : DOWN)) return s_tries++ < 4 ? press(wish) : 0;
        if (click != YES) return 0;
        click = MENU;
        return wish ? press(button(YES)) : 0;
    }
    if (click != YES) return 0;
    click = MENU;
    return press(button(YES));
}

/* For the test robot: "x y buttons" puts the pointer somewhere, "wheel n" turns the wheel, "off" gives it back; it answers what is known. */
int command(const char *text, char *reply, int cap) {
    int buttons = 0;
    float x, y;
    if (text && std::sscanf(text, "wheel %d", &buttons) == 1) s_wheel = buttons;
    else if (text && std::sscanf(text, "%f %f %d", &x, &y, &buttons) >= 2) { s_testing = true; s_test = {x, y, (buttons & 1) != 0, (buttons & 2) != 0, true}; }
    else if (text && !std::strcmp(text, "off")) s_testing = false;
    std::snprintf(reply, (size_t)cap, "line %d %d %d %d %x age %d, step %d command %d card %d, pressed %x", s_line.x, s_line.y, s_line.w, s_line.h, s_line.from, s_line.age, byte(kStep), byte(kCommand), byte(kCard), s_last);
    return 0;
}

struct Register {
    Register() {
        func_override_add("bof4.mouse.frame", kFrame, frame, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.mouse.portrait", kPortrait, portrait, kPortraitIs, 4, FO_CREDIT_SELF);
        psx_mod_register_command("bof4.mouse", command);
    }
} s_register;

}  // namespace

uint16_t bof4_mouse_press() { return s_last = mouse_on() ? mouse() : 0; }
bool bof4_mouse_click() { return mouse_on() && pointer().left; }
void bof4_mouse_clicked() { s_clicked = SDL_GetTicks(); }
void bof4_mouse_spent() { s_spent = true; }
void bof4_mouse_wheel(int steps) { s_wheel = std::clamp(s_wheel + steps, -8, 8); }
