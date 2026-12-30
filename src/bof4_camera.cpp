/* A free camera: the right stick turns and tilts the view of a map.
 *
 * The game knows four views, a quarter turn apart, and L1 and R1 go from one to the next. Its scripts and puzzles count on
 * those. So the game keeps its own angle, and only what is drawn, and which way the direction buttons lead, is turned beyond
 * it. Half way to the next view that one becomes the game's own. Where a map allows less, as rooms without a front wall do,
 * so does this. The camera's record, the rules of each map and the turning code are from the documentation of bof4-recomp. */
#include "bof4_where.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "bof4_camera.h"
#include "bof4_options.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kPitch = us(0x8013818C), kYaw = us(0x8013818E);       /* 0x1000 is all the way round */
constexpr uint32_t kMode = us(0x80114850), kField = us(0x80114870), kBusy = us(0x801172AA);    /* 2: a map; 0: walking about; bit 0x40: nobody may walk now */
constexpr uint32_t kMap = us(0x8011C944), kSection = us(0x8011C946), kArea = us(0x80116BE8);   /* +0x30 of the area: three bytes for each section */
constexpr uint32_t kScene = us(0x801420A4), kArrows = us(0x801D9948), kCompass = us(0x801CE370);
constexpr uint32_t kAway = us(0x8011A94A);                 /* bit 0: the compass is put away; bit 1: it begins anew */
constexpr int kWorld = 0x805, kPlains = 0x823, kMost = 0x200;    /* two maps with a camera of their own; half way to the next view */
constexpr int kLower = -0x50, kHigher = 0x200;         /* how far it tilts: from 32 degrees above the ground to 84. The game's own view is 39 */

int s_turn, s_tilt;                                    /* what is drawn, beyond the game's own angle */
int s_want_turn, s_want_tilt;                          /* what the player asked for; it waits while the game shows a scene */

bool wanted(void) {
    static unsigned seen = ~0u;
    static bool on;
    if (seen != bof4_options_generation) {
        seen = bof4_options_generation;
        on = bof4_option_index("picture.camera") != 0;
        if (!on) s_want_turn = s_want_tilt = 0;
    }
    return on;
}

/* How far this map lets the view turn from where it is. */
void limits(int *low, int *high) {
    const uint32_t area = psx_mod_read_word(kArea), rules = area >> 21 == 0x400 ? psx_mod_read_word(area + 0x30) : 0;
    const uint8_t rule = rules >> 21 == 0x400 ? psx_mod_read_byte(rules + 3 * psx_mod_read_half(kSection)) : 0;
    *low = *high = 0;
    if (rule == 0xFF) *low = -0x1000, *high = 0x1000;
    else if (rule & 1) {                               /* two views, a quarter turn apart */
        const int middle = ((5 - rule) & 3) << 9, from = ((psx_mod_read_half(kYaw) - middle + 0x800) & 0xFFF) - 0x800;
        *low = std::min(0, -0x200 - from), *high = std::max(0, 0x200 - from);
    }
}

int stick(uint8_t at, int fastest) {
    const int far = at - 128, free = std::abs(far) - 28;
    return free <= 0 ? 0 : (far < 0 ? -1 : 1) * (1 + std::min(free, 96) * (fastest - 1) / 96);
}

/* Nearer to it, a fifth of the way in each step. */
void ease(int *is, int to) {
    const int far = to - *is;
    *is = std::abs(far) < 6 ? to : *is + far / 5 + (far > 0 ? 1 : -1);
}

/* With the view as it is drawn. */
template <class Then> void as_drawn(Then then) {
    const uint16_t yaw = psx_mod_read_half(kYaw), pitch = psx_mod_read_half(kPitch);
    psx_mod_write_half(kYaw, (uint16_t)((yaw + s_turn) & 0xFFF));
    psx_mod_write_half(kPitch, (uint16_t)(pitch + s_tilt));
    then();
    psx_mod_write_half(kYaw, yaw);
    psx_mod_write_half(kPitch, pitch);
}

int original_as_drawn(CPUState *cpu) {
    if (!s_turn && !s_tilt) return 0;
    as_drawn([cpu] { func_override_call_original(cpu); });
    return 1;
}

/* The compass is drawn at +0xC, +0x10 of its record, and slides up and down by itself; its first step sets both. */
int compass(CPUState *cpu) {
    static unsigned seen = ~0u;
    static int choice;
    if (seen != bof4_options_generation) seen = bof4_options_generation, choice = bof4_option_index("picture.compass");
    const uint32_t at = cpu->gpr[4];
    const uint8_t state = psx_mod_read_byte(kAway);
    if (!psx_mod_read_byte(at + 4) || state & 2) {     /* the first step: here instead, for the place to be right at once */
        psx_mod_write_byte(kAway, state & 0xFD);
        psx_mod_write_byte(at + 4, 1);
        psx_mod_write_byte(at + 0x4E, 0);
        psx_mod_write_word(at + 0x10, (uint32_t)(state & 1 ? -0x30 : 0x10));
    }
    psx_mod_write_word(at + 0xC, (uint32_t)(0x10 - (choice == 2 ? 1000 : choice ? 0 : std::max(0, psx_mod_widescreen_view_x_margin()))));
    return original_as_drawn(cpu);
}

constexpr uint32_t kArrowsIs[] = {code(0x801D9948, 0, 0x3084F000), code(0x801D9948, 1, 0x24024000), code(0x801D9948, 2, 0x10820028), code(0x801D9948, 3, 0x28824001)}, kCompassIs[] = {code(0x801CE370, 0, 0x27BDFFD0), code(0x801CE370, 1, 0xAFB00018), code(0x801CE370, 2, 0x00808021), code(0x801CE370, 3, 0x3C048012)};

struct Register {
    Register() {
        func_override_add("bof4.camera.scene", kScene, original_as_drawn, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.camera.arrows", kArrows, original_as_drawn, kArrowsIs, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.camera.compass", kCompass, compass, kCompassIs, 4, FO_CREDIT_SELF);
    }
} s_register;

}  // namespace

int bof4_camera_turn(void) { return s_turn; }
int bof4_camera_tilt(void) { return s_tilt; }

/* Before each step of the game. */
void bof4_camera_step(void) {
    if (!wanted() && !s_turn && !s_tilt) return;
    const int map = psx_mod_read_half(kMap), mode = psx_mod_read_half(kMode);
    if (mode == 6) s_want_turn = 0;                    /* L1 and R1 turn it back into place */
    const bool on = wanted() && mode == 2 && !psx_mod_read_byte(kField) && !(psx_mod_read_half(kBusy) & 0x40) && map != kWorld && map != kPlains;
    uint8_t at[4];
    if (on && psx_mod_read_local_pad_sticks(0, at)) {
        int low, high;
        const int turn = stick(at[2], 0x30), tilt = stick(at[3], 0x18);
        limits(&low, &high);
        s_want_turn = std::clamp(s_want_turn + turn, low, high);
        s_want_tilt = std::clamp(s_want_tilt + tilt, kLower, kHigher);
        if (!turn && std::abs(s_want_turn) < 0x18) s_want_turn = 0;      /* close to the game's own view is that view */
        if (!tilt && std::abs(s_want_tilt) < 0x10) s_want_tilt = 0;
        if (std::abs(s_want_turn) > kMost) {
            const int quarter = s_want_turn > 0 ? 0x400 : -0x400;
            psx_mod_write_half(kYaw, (uint16_t)((psx_mod_read_half(kYaw) + quarter) & 0xFFF));
            s_want_turn -= quarter;
            s_turn -= quarter;
        }
    }
    ease(&s_turn, on ? s_want_turn : 0);
    ease(&s_tilt, on ? s_want_tilt : 0);
}
