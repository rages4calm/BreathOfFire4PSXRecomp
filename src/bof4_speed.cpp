/* How fast the game really runs, for the log and the problem report: "it is slow" can be the phone, the heat or one place on
 * the map, and these numbers tell them apart. Nothing is written while all is well, but for one line every ten minutes. */
#include "bof4_where.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#include "bof4_options.h"
#include "bof4_touch.h"
#include "mod_plugins.h"
#include "psx_sdl.h"
#include "render_thread.h"

#if defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#elif defined(__ANDROID__)
#include <sys/system_properties.h>
#endif

extern "C" int psx_audio_out_stats(double *fill_ms, double *target_ms, uint64_t *underruns, uint64_t *overflow_drops, double *correction, int *legacy, int *host_rate);      /* main.cpp of the toolkit */

namespace {
constexpr uint32_t kBlanks = us(0x80176514);               /* the PlayStation's own count of pictures, about 59.8 a second */
constexpr uint32_t kMode = us(0x80114850), kMap = us(0x8011C944);
constexpr double kRate = 59.82;
constexpr int kSlow = 96, kFast = 110;                 /* per cent; above it the player is fast-forwarding */

struct Count { int seconds = 0, slow = 0, worst = 100, mode = 0, map = 0, dry = 0; double sum = 0, longest = 0, waited = 0; };
Count s_long, s_minute;
double s_last = 0, s_time = 0, s_gap = 0;
uint32_t s_seen = 0, s_made = 0;
uint64_t s_dry = 0;
double s_delay = 0, s_waited = 0;

/* How often the sound ran dry since the start: each time one hears a gap. */
uint64_t dry() {
    double fill, target, correction;
    uint64_t times = 0, lost;
    int old, rate;
    psx_audio_out_stats(&fill, &target, &times, &lost, &correction, &old, &rate);
    s_delay = target;
    return times;
}

/* How long the game has waited for the thread that draws, since the start. Next to nothing: the time goes to the game itself. */
double waited() {
    RtStats now;
    rt_get_stats(&now);
    return (double)(now.backpressure_ns + now.ring_full_ns + now.acquire_ns) / 1e6;
}

/* The processor's name, for the same reason: the log already names the graphics card. */
std::string processor() {
#if defined(__x86_64__) || defined(__i386__)
    unsigned r[12] = {};
    if (__get_cpuid_max(0x80000000u, nullptr) < 0x80000004u) return "unknown";
    for (unsigned i = 0; i < 3; i++) __get_cpuid(0x80000002u + i, &r[4 * i], &r[4 * i + 1], &r[4 * i + 2], &r[4 * i + 3]);
    char name[49] = {};
    std::memcpy(name, r, 48);
#elif defined(__APPLE__)
    char name[128] = {};
    size_t n = sizeof name - 1;
    sysctlbyname("machdep.cpu.brand_string", name, &n, nullptr, 0);
#elif defined(__ANDROID__)
    char name[PROP_VALUE_MAX] = {};
    if (__system_property_get("ro.soc.model", name) < 1) __system_property_get("ro.board.platform", name);
#else
    char name[1] = {};
#endif
    std::string s(name);
    s.erase(0, s.find_first_not_of(' '));
    s.erase(s.find_last_not_of(' ') + 1);
    return s.empty() ? "unknown" : s;
}

bool s_second = false;                                 /* the picture is drawn on a second core */
void say(const Count &c, const char *what) {
    std::printf("[speed] %s: %d seconds at %.0f%%, slowest %d%%, longest step %.0f ms, %d slow", what, c.seconds, c.sum / std::max(1, c.seconds), c.worst, c.longest, c.slow);
    if (c.slow) std::printf(" (worst: map %X, mode %d)", (unsigned)c.map, c.mode);
    if (c.dry) std::printf(", %d gaps in the sound", c.dry);
    if (s_second) std::printf(", waited %.0f ms for the second core", c.waited);
    std::printf("\n");
    std::fflush(stdout);
}
void add(Count &c, int speed, double longest) {
    ++c.seconds; c.sum += speed; c.longest = std::max(c.longest, longest);
    c.slow += speed < kSlow;
    if (speed < c.worst) { c.worst = speed; c.mode = psx_mod_read_half(kMode); c.map = psx_mod_read_half(kMap); }
}

/* The picture can be drawn on a core of its own (docs/RENDER_THREAD.md of the toolkit), which reads these variables right after the session has started. The core that
 * runs the game then has about a tenth less to do. On Windows a third thread hands the finished picture to the screen: where the driver waits for the screen (exclusive
 * full screen), a picture that is a little late no longer holds up the game and its sound. We could try it on one graphics card only, so Automatic takes it where it is
 * needed: from the start after one in which the game was slow or the sound had gaps. Variables from outside count more; ours are marked, as a restarted game finds them
 * still set.
 * Up to six pictures may wait for that thread, not two as by default: a driver can take a tenth of a second for its first look at a new effect, and with two the game and its
 * music stood still for as long. Nothing gets later by that while the card keeps up, and pictures the screen has no time for are left out.
 * Automatic goes back to the old way when the game did not live through its first quarter of a minute three times in a row: a graphics driver may not like it. */
constexpr char kNeeded[] = "screen.drawing_needed";    /* lines of bof4.ini, no options: "1" once the game was slow here, */
constexpr char kTried[] = "screen.drawing_tried";      /* and how many starts did not come far since, or "fine" */
constexpr int kTries = 3, kFineAfter = 15;             /* seconds */
bool s_trial = false;

void put(const char *name, const char *value) {
#ifdef _WIN32
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}
void draw_on_second_core() {
    std::printf("[speed] processor: %s, %d threads, %d MB of memory\n", processor().c_str(), (int)std::thread::hardware_concurrency(), SDL_GetSystemRAM());
    if (!std::getenv("PSX_RENDER_THREAD_FRAMES")) put("PSX_RENDER_THREAD_FRAMES", "6");
    if (const char *set = std::getenv("PSX_RENDER_THREAD")) s_second = *set == '1';
    if (std::getenv("PSX_RENDER_THREAD") && !std::getenv("BOF4_DRAWING")) return;
    const int choice = bof4_option_index("screen.drawing");     /* automatic, on, off */
    bool on = choice ? choice == 1 : !std::strcmp(bof4_note_get(kNeeded), "1");
    if (on && !choice && std::strcmp(bof4_note_get(kTried), "fine")) {
        const int before = std::atoi(bof4_note_get(kTried));
        if (before >= kTries) { on = false; std::printf("bof4: drawing on a second core did not work here, so it stays off (Display, Draw on a second core)\n"); }
        else { s_trial = true; bof4_note_set(kTried, std::to_string(before + 1).c_str()); }
    }
    s_second = on;
    put("BOF4_DRAWING", "1");
    put("PSX_RENDER_THREAD", on ? "1" : "0");
#ifdef _WIN32
    put("PSX_PRESENT_THREAD", on ? "1" : "0");
#endif
}
/* This minute the game was slow for three seconds, or the sound had two gaps. */
void needed() {
    static bool told = false;
    if (told || bof4_option_index("screen.drawing")) return;
    told = true;
    if (!std::strcmp(bof4_note_get(kNeeded), "1")) return;
    bof4_note_set(kNeeded, "1");
    std::printf("[speed] slow here: from the next start on the picture is drawn on a second core\n");
    std::fflush(stdout);
}
struct Register {
    Register() { psx_mod_register_session_start(draw_on_second_core); }
} s_register;
}  // namespace

/* Once for every step of the game. */
void bof4_speed_step() {
    const double now = (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency();
    const uint32_t made = psx_mod_read_word(kBlanks), pictures = made - s_seen;
    const double gap = now - s_last;
    const uint64_t gaps = dry(), more = gaps - s_dry;
    s_dry = gaps;
    const bool goes_on = s_last > 0 && gap < 1500 && pictures < 120;       /* else a menu, the home screen or a loaded state lies between */
    s_last = now; s_seen = made;
    if (!goes_on) { s_time = 0; s_made = 0; s_gap = 0; return; }
    s_time += gap; s_made += pictures; s_gap = std::max(s_gap, gap);
    s_long.dry += (int)more; s_minute.dry += (int)more;
    if (const double all = waited(); all != s_waited) {
        s_long.waited += all - s_waited; s_minute.waited += all - s_waited;
        s_waited = all;
    }
    if (s_time < 1000) return;
    bof4_sound_delay(s_delay, false);
    const int speed = (int)(s_made * 100000.0 / (s_time * kRate) + 0.5);
    const double longest = s_gap;
    s_time = 0; s_made = 0; s_gap = 0;
    if (static int lived = 0; s_trial && ++lived >= kFineAfter) { s_trial = false; bof4_note_set(kTried, "fine"); }
    if (speed > kFast) return;
    add(s_long, speed, longest); add(s_minute, speed, longest);
    if (s_minute.slow >= 3 || s_minute.dry >= 2) needed();
    if (s_minute.seconds >= 60) { if (s_minute.slow >= 3 || s_minute.dry >= 3) say(s_minute, "slow"); s_minute = {}; }
    if (s_long.seconds >= 600) { say(s_long, "ten minutes"); bof4_sound_delay(s_delay, s_long.dry == 0); s_long = {}; }
}
