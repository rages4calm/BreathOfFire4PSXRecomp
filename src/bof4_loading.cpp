/* Loading without the wait for the disc drive.
 *
 * The toolkit's drive can hand over the same sectors, in the same order, without the time a real one needs to turn, seek and
 * read. Speech, music from the disc and movies keep their own time; the toolkit sees to that. But the game puts each sector
 * on a queue of 23, which it empties once in every step; when the queue is full, it starts the file over. So the drive
 * races while there is room and goes back to its own speed when there is little, and a file that had to start over gets no
 * more hurry. And while the screen is dark for a map to load, the game goes on with its next step as soon as there is something to do.
 *
 * Quick transitions: the fades at a door and around the menu take half as many steps, and at a door the game does not wait for
 * the music to fade out over 16 steps. Fades that belong to a scene, a battle or an inn keep their time. */
#include "bof4_music.h"
#include "bof4_options.h"
#include "cdrom.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kLoad = 0x8013B6F4, kSector = 0x8013B86C;           /* (file); a sector is there: what the drive calls */
constexpr uint32_t kFullQueue = 0x8013B964, kFullQueueToo = 0x8013B89C;       /* where these calls of kLoad come back to: a full queue, a bad sector */
constexpr uint32_t kFile = 0x8011C998, kFirst = kFile + 4, kNext = kFile + 5, kState = kFile + 6, kIdle = kFile + 0x14, kQueue = kFile + 0x1C;       /* a byte for each place on the queue, 0x80: free */
constexpr uint32_t kMode = 0x80114850;
constexpr int kPlaces = 24, kRoom = 8;                 /* place 0 is for the file's first sector */
constexpr int kRate = 12;                              /* sectors for each blank of the screen: with more than 16 the game misses some and reads the file again */
enum { LOADING = 1, READING = 2 };

constexpr uint32_t kFade = 0x8018F880, kFadeStep = 0x8018F524;         /* starts one, beside the game; one step of it (count *, step, ...) */
constexpr uint32_t kFadesOut = 0x8018F5F8, kFadesIn = 0x8018F6C8, kFadesDown = 0x80190E44;     /* where a fade beside the game calls that step from; the last goes down into a place on the world map */
constexpr uint32_t kDoors = 0x8018DE00, kDoorsEnd = 0x8018F474;        /* the game's modes: a map is there, a door, the menu and back */
constexpr uint32_t kMusicOut = 0x8018DF6C, kAtDoor = 0x8018E1C0, kDoorSteps = 0x80116BD4;      /* the music of this map ends, over this many steps */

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

int load(CPUState *cpu) {
    const uint32_t file = cpu->gpr[4] & 0xFFFF, from = cpu->gpr[31];
    s_careful = from == kFullQueue || from == kFullQueueToo ? file : ~0u;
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
    cdrom_set_speed(room > kRoom && psx_mod_read_half(kFile) != s_careful ? 0 : 1);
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
    if (!fast() || psx_mod_read_half(kMode) != LOADING) return -1;
    psx_mod_write_half(kIdle, 0);                      /* steps without a new sector: at 300, which is 10 seconds as a rule, the game starts the file over */
    const uint32_t first = psx_mod_read_byte(kFirst);
    return psx_mod_read_byte(kState) == READING && psx_mod_read_byte(kQueue + first) & 0x80 ? 1 : 0;       /* without any pause the drive gets no turn */
}
