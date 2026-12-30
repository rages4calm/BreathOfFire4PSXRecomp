/* Touch buttons, the game's half (Android). The buttons themselves are launcher/android/java/TouchOverlay.java.
 *
 * In: one word with what is pressed on the screen. It goes in where the game reads its controller (bof4_buttons.cpp), as the
 * button the player has given that job in the game's own settings, so "Menu" opens the menu whatever they chose.
 *
 * Out: what the player is doing, so the screen shows only the buttons that do something there. Where that is not known
 * (the opening, the title, a movie) every button is shown, with the PlayStation's own signs.
 *
 * Compiled everywhere, so the tests can press the same buttons on a computer (command bof4.touch). */
#include "bof4_where.h"
#include "bof4_touch.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "bof4_options.h"
#include "host_overlay.h"
#include "mod_plugins.h"
#include "psx_savestate_menu.h"
#include "psx_sdl.h"

extern "C" int psx_rewind_is_open(void);
extern "C" int psx_rewind_enabled(void);
extern "C" void replay_host_set_fast_forward(int enabled);

namespace {
constexpr uint32_t kMode = us(0x80114850), kMap = us(0x8011C944), kButtons = us(0x80116D84), kFile = us(0x8011C998), kWaiting = us(0x8011B898), kMapDoes = us(0x8011936D);
enum { kWorld = 0x805, kMist = 0x433, kLogo = 571, kTitle = 572 };        /* the last two: the file that was loaded last */
enum Does { YES, BACK, ACT, MENU, DASH, TURN_LEFT, TURN_RIGHT };          /* places in kButtons */
enum : uint32_t { A = 1, B = 2, X = 4, Y = 8, L = 16, R = 32, T_START = 64, T_SELECT = 128, UP = 256, RIGHT = 512, DOWN = 1024, LEFT = 2048, LEAD = 4096 };
enum State { UNKNOWN = 0, FIELD = 1, DIALOGUE = 2, IN_MENU = 3, BATTLE = 4, PANEL = 5, STATES = 6, WORLD = 7, TWO_GROUPS = 8, BIG_MAP = 9 };
enum { CONTROLLER = 0x100, READY = 0x200, RUN_SHIFT = 10, REWIND = 0x1000, TAPS = 0x2000, STILL = 0x4000, OFF = 0x8000 };        /* RUN: 2 bits, 1 hold the button to run, 2 always runs; STILL: the game waits for the page of the buttons */
enum : uint16_t { P_R2 = 1 << 1, P_L1 = 1 << 2, P_R1 = 1 << 3, P_TRIANGLE = 1 << 4, P_CIRCLE = 1 << 5, P_CROSS = 1 << 6, P_SQUARE = 1 << 7, P_SELECT = 1 << 8,
                  P_START = 1 << 11, P_UP = 1 << 12, P_RIGHT = 1 << 13, P_DOWN = 1 << 14, P_LEFT = 1 << 15 };

/* The screen's own thread writes and asks here, also while the game ends: nothing below may need more than these. */
std::atomic<uint32_t> s_pressed{0}, s_tapped{0};        /* now, and since the game last looked: a quick tap is over before it looks again */
std::atomic<int> s_state{UNKNOWN}, s_run{1}, s_below{0};
std::atomic<Uint64> s_seen{0};                          /* when the game last read its controller */

/* The button for a job; `usual` before the game has made its list. */
uint16_t button(Does job, uint16_t usual) {
    const uint16_t is = psx_mod_read_half(kButtons + 2 * job);
    return is ? is : usual;
}

int now_doing() {
    const int file = psx_mod_read_half(kFile), map = psx_mod_read_half(kMap);
    switch (const int mode = psx_mod_read_half(kMode)) {
    case 2: case 6:
        if (file == kLogo || file == kTitle) return UNKNOWN;
        if (map == kWorld) return psx_mod_read_byte(kMapDoes) == 5 ? BIG_MAP : WORLD;      /* 3 while one walks there, 5 with the whole land in view */
        return map == kMist || (map && psx_mod_read_half(kWaiting) == map) ? TWO_GROUPS : FIELD;
    case 4: return DIALOGUE;
    case 5: return BATTLE;
    default: return mode == 3 || mode == 7 || mode == 8 || mode == 10 ? IN_MENU : UNKNOWN;
    }
}
}  // namespace

uint16_t bof4_touch_pad() {
    const int state = now_doing();
    const bool walking = state == FIELD || state == WORLD || state == TWO_GROUPS;
    s_state = state;
    s_run = bof4_option_index("comfort.run") ? 2 : 1;
    const Uint64 now = SDL_GetTicks(), before = s_seen.exchange(now);
    bof4_speed_step();
    const uint32_t tapped = s_tapped.exchange(0), t = s_pressed | (now - before < 250 ? tapped : 0);     /* not one from before a movie */
    if (!t) return 0;
    uint16_t out = 0;
    /* The American game: cross yes, triangle back, square the menu, circle the rest. The Japanese one: circle, cross, triangle, square. */
    constexpr uint16_t kYes = kJapan ? P_CIRCLE : P_CROSS, kBack = kJapan ? P_CROSS : P_TRIANGLE, kMenu = kJapan ? P_TRIANGLE : P_SQUARE, kRest = kJapan ? P_SQUARE : P_CIRCLE;
    const bool land = kJapan && state == WORLD;        /* there the button for the rest shows the whole land, here the one that acts */
    if (t & A) out |= button(YES, kYes);
    if (t & B) out |= land ? button(BACK, kBack) : walking ? button(DASH, kRest) : state == BIG_MAP ? kRest : button(BACK, kBack);
    if (t & X) out |= walking ? button(MENU, kMenu) : kMenu;
    if (t & Y) out |= land ? kRest : walking ? button(ACT, kBack) : kRest;
    if (t & L) out |= walking ? button(TURN_RIGHT, P_L1) : P_L1;
    if (t & R) out |= walking || state == BATTLE ? button(TURN_LEFT, P_R1) : P_R1;                        /* in a battle: the second page of commands */
    if (t & LEAD) out |= P_R2;
    if (t & T_START) out |= P_START;
    if (t & T_SELECT) out |= P_SELECT;
    if (t & UP) out |= P_UP;
    if (t & RIGHT) out |= P_RIGHT;
    if (t & DOWN) out |= P_DOWN;
    if (t & LEFT) out |= P_LEFT;
    return out;
}

int bof4_touch_below() { return s_below; }

namespace {
void press(uint32_t buttons) { s_tapped |= buttons; s_pressed = buttons; }
/* The player wants no buttons on the screen at all. Asked for only when the game runs: before that nobody knows its folder. */
bool off() {
    static std::atomic<unsigned> seen{0};
    static std::atomic<bool> none{false};
    if (const unsigned now = bof4_options_generation; seen != now) { none = !std::strcmp(bof4_option_get("phone.touch"), "false"); seen = now; }
    return none;
}
int state_word() {
    int s = s_state;
    const Uint64 seen = s_seen;                                                /* before the clock: the game may look in between */
    if (SDL_GetTicks() - seen > 1000) s = UNKNOWN;                            /* a movie, or the game is starting */
    /* A finger can do everything in our own settings (bof4_menu.cpp), in the toolkit's two screens it cannot. */
    const bool taps = bof4_menu_is_open() && !psx_savestate_menu_is_open() && !psx_rewind_is_open();
    if (psx_savestate_menu_is_open() || bof4_menu_on_saves()) s = STATES;
    else if (bof4_menu_is_open() || psx_rewind_is_open()) s = PANEL;
#if defined(PSX_SDL3)
    const bool pad = SDL_HasGamepad();
#else
    const bool pad = false;
#endif
    /* The settings menu needs the graphics chip. Where that does not start, the game is drawn without it, and still needs its buttons. */
    const bool ready = bof4_menu_is_ready() || seen;
    return s | (pad ? CONTROLLER : 0) | (ready ? READY : 0) | (ready && off() ? OFF : 0) | s_run << RUN_SHIFT | (psx_rewind_enabled() ? REWIND : 0) | (taps ? TAPS : 0)
           | (psx_host_pause_request_held() ? STILL : 0);
}

/* For the test robot: a word in hex presses the buttons; answers the state. */
int command(const char *text, char *reply, int cap) {
    if (text && *text) press((uint32_t)std::strtoul(text, nullptr, 16));
    std::snprintf(reply, (size_t)cap, "%x", state_word());
    return 0;
}
struct Register {
    Register() { psx_mod_register_command("bof4.touch", command); }
} s_register;
}  // namespace

#if defined(__ANDROID__)
#include <jni.h>
extern "C" const char *gl_renderer_failure(void);
#define JAVA(ret, name) extern "C" JNIEXPORT ret JNICALL Java_org_breathoffire4_companion_GameActivity_##name
/* What Android does by itself for a library that shows its JNI_OnLoad; ours is hidden (CMakeLists.txt). */
extern "C" jint JNI_OnLoad(JavaVM *vm, void *reserved);
JAVA(void, nativeLoaded)(JNIEnv *env, jclass) {
    JavaVM *vm = nullptr;
    if (!env->GetJavaVM(&vm)) JNI_OnLoad(vm, nullptr);
}
JAVA(void, nativeButtons)(JNIEnv *, jclass, jint buttons) { press((uint32_t)buttons); }
JAVA(jint, nativeState)(JNIEnv *, jclass) { return state_word(); }
/* Why the settings menu cannot open, one line; empty when it can, "starting" when it only has to wait. */
JAVA(jstring, nativeNoMenu)(JNIEnv *env, jclass) {
    char why[200] = "";
    if (!bof4_menu_is_ready()) {
        const char *said = gl_renderer_failure();
        if (!said || !*said) said = bof4_menu_missing();
        size_t n = 0;
        for (; said && *said && *said != '\n' && n + 1 < sizeof why; ++said) why[n++] = *said >= ' ' && *said < 127 ? *said : ' ';
        why[n] = 0;
        if (!n) std::snprintf(why, sizeof why, "starting");
    }
    return env->NewStringUTF(why);
}
JAVA(void, nativePause)(JNIEnv *, jclass, jboolean paused) { psx_host_pause_request(paused); }
JAVA(void, nativeBelow)(JNIEnv *, jclass, jboolean below) { s_below = below ? 1 : 0; }
JAVA(void, nativeFast)(JNIEnv *, jclass, jboolean on) { replay_host_set_fast_forward(on ? 1 : 0); }
#endif
