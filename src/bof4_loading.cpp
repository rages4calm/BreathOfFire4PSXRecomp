/* Loading without the wait for the disc drive.
 *
 * The toolkit's drive can hand over the same sectors, in the same order, without the time a real one needs to turn, seek and
 * read. Speech, music from the disc and movies keep their own time; the toolkit sees to that. But the game puts each sector
 * on a queue of 23, which it empties once in every step; when the queue is full, it starts the file over. So the drive
 * races while there is room and goes back to its own speed when there is little. A file with sounds has a head for each set of
 * them, and the game remembers only one: with two of them on the queue it takes the second for the first, and starts over. So the
 * drive also waits until the head has been read, and at the end of a set until its sounds are in the sound chip. A file that had to
 * start over, for whatever reason, gets no more hurry. And while the screen is dark for a map to load, the game goes on with its next
 * step as soon as there is something to do.
 *
 * All of that makes the pictures in which a file comes twice as much work as others, many in a row. A computer that is only just fast
 * enough then falls behind and the music stops, after every fight. So as long as less than half of the sound's reserve is there, the
 * drive and the steps keep their own time.
 *
 * Quick transitions: the fades at a door and around the menu take half as many steps, and at a door the game does not wait for
 * the music to fade out over 16 steps. Fades that belong to a scene, a battle or an inn keep their time. */
#include "bof4_where.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "bof4_files.h"
#include "bof4_music.h"
#include "bof4_options.h"
#include "cdrom.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

extern "C" int psx_audio_out_stats(double *fill_ms, double *target_ms, uint64_t *underruns, uint64_t *overflow_drops, double *correction, int *legacy, int *host_rate);      /* main.cpp of the toolkit */

namespace {

constexpr uint32_t kLoad = us(0x8013B6F4), kSector = us(0x8013B86C);           /* (file); a sector is there: what the drive calls */
constexpr uint32_t kFullQueue = behind(0x8013B964, 0x8013B6F4), kBadSector = behind(0x8013B89C, 0x8013B6F4), kBadSounds = behind(0x8013C608, 0x8013B6F4);       /* where these calls of kLoad come back to; the last also when no sector came for long */
constexpr uint32_t kFile = us(0x8011C998), kFirst = kFile + 4, kNext = kFile + 5, kState = kFile + 6, kIdle = kFile + 0x14, kQueue = kFile + 0x1C, kHeads = kFile + 0x34;       /* for each place on the queue a byte, 0x80: free; and a word, -1: a new set of sounds begins here */
constexpr uint32_t kPartLeft = us(0x8011CC98);             /* bytes of this part of the file that are still to come */
constexpr uint32_t kMode = us(0x80114850);
constexpr uint8_t kSounds = 4;                         /* what is on a place of the queue: a piece of sounds */
constexpr int kPlaces = 24, kRoom = 8;                 /* place 0 is for the file's first sector */
constexpr int kRate = 12;                              /* sectors for each blank of the screen: with more than 16 the game misses some and reads the file again */
enum { LOADING = 1, READING = 2 };

constexpr uint32_t kFade = us(0x8018F880), kFadeStep = us(0x8018F524);         /* starts one, beside the game; one step of it (count *, step, ...) */
constexpr uint32_t kFadesOut = behind(0x8018F5F8, 0x8018F524), kFadesIn = behind(0x8018F6C8, 0x8018F524), kFadesDown = behind(0x80190E44, 0x8018F524);     /* where a fade beside the game calls that step from; the last goes down into a place on the world map */
constexpr uint32_t kDoors = us(0x8018DE00), kDoorsEnd = us(0x8018F474);        /* the game's modes: a map is there, a door, the menu and back */
constexpr uint32_t kMusicOut = us(0x8018DF6C), kAtDoor = behind(0x8018E1C0, 0x8018DF6C), kDoorSteps = us(0x80116BD4);      /* the music of this map ends, over this many steps */


uint32_t s_careful = ~0u;                              /* the file that had to start over */

bool s_fast, s_quick, s_door;                          /* s_door: the fade that runs belongs to a door or the menu */

bool fast(void) {
    static unsigned seen = ~0u;
    if (seen != bof4_options_generation) {
        seen = bof4_options_generation;
        s_fast = bof4_option_index("comfort.loading") != 0;
        s_quick = bof4_option_index("comfort.transitions") != 0;
    }
    return s_fast;
}

/* A song the player chose from the jukebox is on its way: no wait for that either. */
bool hurry(void) { return fast() || bof4_jukebox_waits(); }

/* The computer is behind. Not for the test robot: it plays without a clock, and its runs have to be the same each time. */
bool behind(void) {
    static const bool looks = !bof4_started_with("--hidden-window") || std::getenv("BOF4_BREATHER");
    static bool is = false;
    double fill = 0, target = 0, correction;
    uint64_t times, lost;
    int old, rate;
    if (!looks) return false;
    psx_audio_out_stats(&fill, &target, &times, &lost, &correction, &old, &rate);
    is = target > 0 && fill < target * (is ? 0.8 : 0.5);
    return is;
}

int load(CPUState *cpu) {
    bof4_files_place();
    const uint32_t file = cpu->gpr[4] & 0xFFFF, from = cpu->gpr[31];
    s_careful = from == kFullQueue || from == kBadSector || from == kBadSounds ? file : ~0u;
    if (s_careful == file) {
        std::fprintf(stderr, "[bof4] loading: file %u starts over (%08x, reason %u), now at the drive's own speed\n", file, from, psx_mod_read_byte(kFile + 0x12));
        cdrom_set_speed(1);
    }
    bof4_jukebox_load(file);
    return 0;
}

int sector(CPUState *) {
    if (!hurry()) return 0;
    int room = 0, place = psx_mod_read_byte(kNext);
    while (place < kPlaces && room < kPlaces && psx_mod_read_byte(kQueue + (uint32_t)place) & 0x80) {
        room++;
        if (++place == kPlaces) place = 1;
    }
    bool head = false, sounds = false;
    for (uint32_t i = 0; i < (uint32_t)kPlaces; i++) {
        if (psx_mod_read_byte(kQueue + i) != kSounds) continue;
        sounds = true;
        head |= psx_mod_read_word(kHeads + 4 * i) == ~0u;
    }
    const bool ends = sounds && psx_mod_read_word(kPartLeft) <= 4 * 2048;
    cdrom_set_speed(room > kRoom && !head && !ends && psx_mod_read_half(kFile) != s_careful && !behind() ? 0 : 1);
    return 0;
}

int fade(CPUState *cpu) {
    fast();
    s_door = s_quick && cpu->gpr[31] >= kDoors && cpu->gpr[31] < kDoorsEnd;
    return 0;
}

int fade_step(CPUState *cpu) {
    const uint32_t from = cpu->gpr[31];
    if (s_door && (from == kFadesOut || from == kFadesIn || from == kFadesDown)) cpu->gpr[5] = (uint32_t)((int32_t)(int16_t)cpu->gpr[5] * 2);
    return 0;
}

int music_out(CPUState *cpu) {
    fast();
    if (s_quick && cpu->gpr[31] == kAtDoor && psx_mod_read_half(kDoorSteps) == 16) psx_mod_write_half(kDoorSteps, 6);
    return 0;
}

struct Register {
    Register() {
        func_override_add("bof4.loading.load", kLoad, load, FO_CREDIT_SELF);
        func_override_add("bof4.loading.sector", kSector, sector, FO_CREDIT_SELF);
        func_override_add("bof4.loading.fade", kFade, fade, FO_CREDIT_SELF);
        func_override_add("bof4.loading.fade_step", kFadeStep, fade_step, FO_CREDIT_SELF);
        func_override_add("bof4.loading.music", kMusicOut, music_out, FO_CREDIT_SELF);
    }
} s_register;

}  // namespace

void bof4_loading_step(void) {
    const int speed = hurry() ? 0 : 1;                 /* 0: no wait at all */
    if (cdrom_get_game_speed() == speed) return;
    cdrom_set_instant_rate(kRate);
    cdrom_set_game_speed(speed);
    cdrom_set_speed(speed);
}

int bof4_loading_blanks(void) {
    static uint32_t was = 0;
    static int calm = 0;
    if (!fast() || psx_mod_read_half(kMode) != LOADING) { calm = 0; return -1; }
    const uint32_t now = psx_mod_read_word(kFile) ^ psx_mod_read_word(kFirst);
    calm = now == was ? calm + 1 : 0;
    was = now;
    if (calm < 600) psx_mod_write_half(kIdle, 0);      /* steps without a new sector: at 300, which is 10 seconds as a rule, the game starts the file over. These steps are shorter */
    if (behind()) return -1;
    const uint32_t first = psx_mod_read_byte(kFirst);
    return psx_mod_read_byte(kState) == READING && psx_mod_read_byte(kQueue + first) & 0x80 ? 1 : 0;       /* without any pause the drive gets no turn */
}
