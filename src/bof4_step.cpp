/* What this port does once in every step of the game. */
#include <initializer_list>
#include "bof4_options.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kVSync = 0x801617B4;                /* VSync, which the game waits in: menus, movies and the title too */

int vsync(CPUState *) {
    bof4_screen_step();
    bof4_uncut_step();
    bof4_store_step();
    for (const uint32_t shortcut : {PSX_MOD_SHORTCUT_REWIND, PSX_MOD_SHORTCUT_SAVE_STATE_MENU, PSX_MOD_SHORTCUT_FAST_FORWARD, PSX_MOD_SHORTCUT_FAST_FORWARD_TOGGLE})
        psx_mod_allow_direct_shortcut(shortcut);       /* one button alone, if the player chose that; each session forgets it */
    return 0;
}

struct Register {
    Register() { func_override_add("bof4.step", kVSync, vsync, FO_CREDIT_SELF); }
} s_register;

}  // namespace
