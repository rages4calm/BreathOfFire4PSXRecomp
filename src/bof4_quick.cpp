/* The option "Transitions", as far as it is not about fades (those are in bof4_loading.cpp): where one only waits, a button ends the
 * wait. That is a message in a battle, which stands for a second and a half, and the night at an inn or in the tent, which lasts as
 * long as its melody. And the empty box between two pages of a conversation is there for a moment only. The scenes of the story
 * keep their own time: people, music and pictures belong together there.
 *
 * And the option "Auto-advance text": the box waits for a button in two places, before the next page and at the end of a talk. Both only
 * ask whether one was just pressed, so after a while they are told that one was. A question and a box the story closes itself are not
 * among them. */
#include "bof4_where.h"
#include "bof4_options.h"
#include "bof4_voice.h"
#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kPressed = us(0x80116D3A);              /* the buttons that were just pressed */

constexpr uint32_t kPage = us(0x8014D274), kBox = us(0x8011DECC);              /* the box waits for the button that turns the page; then its state is 1, and it stays empty for the steps at +6 */

constexpr uint32_t kEnd = us(0x8014D18C), kReadTo = 0x10;  /* the box waits for the button that ends the talk; how far its text is */

constexpr uint32_t kMessages = us(0x801C35CC), kList = us(0x8011DFD8); /* shows the first of four messages: its text (-1: none), the steps left (-1: until something else takes it away) */
constexpr uint32_t kMessagesCode[] = {code(0x801C35CC, 0, 0x3C028012), code(0x801C35CC, 1, 0x9442DEE4), code(0x801C35CC, 2, 0x27BDFFD8), code(0x801C35CC, 3, 0xAFBF0020)};

/* A night. The record it gets: +1 how far it is, 2 while the melody plays; kWho 2: a night the story sends. The melody comes from the
 * disc and ends when the disc has got as far as kMelodyEnd, so that is how it is ended here too: its player then comes to rest by itself. */
constexpr uint32_t kNight = us(0x801E25E0), kWho = us(0x8011B697), kMelodyEnd = us(0x8011CCDC);
constexpr uint32_t kNightCode[] = {code(0x801E25E0, 0, 0x27BDFFE0), code(0x801E25E0, 1, 0xAFB00010), code(0x801E25E0, 2, 0x00808021), code(0x801E25E0, 3, 0xAFBF001C)};

bool quick() {
    static unsigned seen = ~0u;
    static bool is = false;
    if (seen != bof4_options_generation) {
        seen = bof4_options_generation;
        is = bof4_option_index("comfort.transitions") == 1;
    }
    return is;
}
bool pressed() { return quick() && psx_mod_read_half(kPressed); }

/* Has the finished text been there for as long as the player chose? A button starts it anew, and so does the voice while it reads. */
bool stood_long_enough() {
    static constexpr int kSteps[] = {0, 30, 60, 90, 150};  /* 30 steps a second */
    static unsigned seen = ~0u;
    static int wait = 0, stood = 0;
    static uint32_t text = 0;
    if (seen != bof4_options_generation) {
        seen = bof4_options_generation;
        wait = kSteps[bof4_option_index("comfort.auto_advance")];
    }
    if (!wait) return false;
    const uint32_t now = psx_mod_read_word(psx_mod_read_word(kBox) + kReadTo);
    if (now != text || psx_mod_read_half(kPressed) || bof4_voice_talking()) { text = now; stood = 0; return false; }
    if (++stood < wait) return false;
    stood = 0;
    return true;
}
void with_a_button(CPUState *cpu) {
    psx_mod_write_half(kPressed, 0x4000);
    func_override_call_original(cpu);
    psx_mod_write_half(kPressed, 0);
}
int end(CPUState *cpu) {
    if (!stood_long_enough()) return 0;
    with_a_button(cpu);
    return 1;
}

int page(CPUState *cpu) {
    const bool go_on = stood_long_enough();
    if (go_on) with_a_button(cpu);
    if (!quick()) return go_on;
    if (!go_on) func_override_call_original(cpu);
    const uint32_t box = psx_mod_read_word(kBox);
    if (psx_mod_read_byte(box) == 1 && psx_mod_read_byte(box + 6) == 8) psx_mod_write_byte(box + 6, 2);
    return 1;
}

int message(CPUState *) {
    if (!pressed()) return 0;
    for (uint32_t at = kList; at < kList + 32; at += 8) {
        if (psx_mod_read_word(at) == 0xFFFFFFFFu) continue;
        if (const int32_t left = (int32_t)psx_mod_read_word(at + 4); left > 1) psx_mod_write_word(at + 4, 1);
        break;
    }
    return 0;
}

int night(CPUState *cpu) {
    if (psx_mod_read_byte(cpu->gpr[4] + 1) == 2 && psx_mod_read_byte(kWho) != 2 && pressed()) psx_mod_write_word(kMelodyEnd, 0);
    return 0;
}

struct Register {
    Register() {
        func_override_add("bof4.quick.page", kPage, page, FO_CREDIT_SELF);
        func_override_add("bof4.quick.end", kEnd, end, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.quick.message", kMessages, message, kMessagesCode, 4, FO_CREDIT_SELF);
        func_override_add_guarded("bof4.quick.night", kNight, night, kNightCode, 4, FO_CREDIT_SELF);
    }
} s_register;

}  // namespace
