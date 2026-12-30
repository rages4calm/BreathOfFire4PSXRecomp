/* What this port does once in every step of the game. */
#include "bof4_where.h"
#include <initializer_list>
#include "bof4_achievements.h"
#include "bof4_ap.h"
#include "bof4_auto.h"
#include "bof4_chests.h"
#include "bof4_lifetime.h"
#include "bof4_map.h"
#include "bof4_music.h"
#include "bof4_options.h"
#include "bof4_playtest.h"
#include "bof4_rando.h"
#include "bof4_voice.h"
#include "bof4_walls.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kVSync = us(0x801617B4);                /* VSync, which the game waits in: menus, movies and the title too */
constexpr uint32_t kFrameWait = behind(0x801396D8, 0x801617B4);            /* where the main loop goes on after it; the loop asks a second time only to know how long it took */

int vsync(CPUState *cpu) {
    bof4_screen_step();
    bof4_picture_step();
    bof4_menu_step();
    bof4_pictures_step();
    bof4_loading_step();
    bof4_guide_wait();
    if (cpu->gpr[31] == kFrameWait) bof4_camera_step(), bof4_buttons_step(cpu), bof4_walls_step(cpu), bof4_cheats_step(), bof4_guide_step(), bof4_map_step(), bof4_chests_step(), bof4_minigames_step(), bof4_jukebox_step(cpu), bof4_ap_field();
    bof4_rando_step();
    bof4_ap_step();
    bof4_music_step();
    bof4_voice_step();
    bof4_uncut_step();
    bof4_store_step();
    bof4_achievements_step();
    bof4_lifetime_step();
    bof4_auto_step();
    bof4_playtest_step();
    for (const uint32_t shortcut : {PSX_MOD_SHORTCUT_REWIND, PSX_MOD_SHORTCUT_SAVE_STATE_MENU, PSX_MOD_SHORTCUT_FAST_FORWARD, PSX_MOD_SHORTCUT_FAST_FORWARD_TOGGLE})
        psx_mod_allow_direct_shortcut(shortcut);       /* one button alone, if the player chose that; each session forgets it */
    return bof4_comfort_wait(cpu);
}

struct Register {
    Register() { func_override_add("bof4.step", kVSync, vsync, FO_CREDIT_SELF); }
} s_register;

}  // namespace
