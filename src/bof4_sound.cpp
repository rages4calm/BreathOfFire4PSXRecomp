/* Sound delay: how long a sound waits between the game and the loudspeaker. The toolkit's own 180 ms never run dry, but a sword
 * is heard well after it has hit. Set anew at every start, before the sound is opened. Automatic starts short and grows where the
 * sound does run dry; a delay the player chose stays. Each time it grows is a gap one hears, so what this computer needed is kept
 * for the next start, and after ten minutes without a gap the next start tries a little less. */
#include <algorithm>
#include <cstdlib>
#include <string>

#include "audio_sync.h"
#include "bof4_options.h"
#include "bof4_touch.h"
#include "mod_plugins.h"

namespace {
#if defined(__ANDROID__)
constexpr int kAutomatic = 120;                        /* a phone stops a program for longer than a computer does */
#else
constexpr int kAutomatic = 80;
#endif
constexpr int kStep = 40, kMost = 240;
constexpr char kLearned[] = "sound.learned";           /* a line of bof4.ini, no option */
int s_start = 0;                                       /* 0: the player chose the delay */

void start() {
    static const int kDelay[] = {kAutomatic, 40, 60, 80, 120, 180};      /* the choices of sound.delay */
    psx_audio_sync_set_enabled(1);
    const int choice = bof4_option_index("sound.delay");
    s_start = choice ? 0 : std::clamp(std::atoi(bof4_note_get(kLearned)) / 20 * 20, kAutomatic, PSX_AUDIO_SYNC_MAX_MS);
    psx_audio_sync_set_target(choice ? kDelay[choice] : s_start);
    if (!choice) psx_audio_sync_set_growth(kStep, kMost);
}

void learn(int delay) {
    const std::string line = delay > kAutomatic ? std::to_string(delay) : "";
    if (line != bof4_note_get(kLearned)) bof4_note_set(kLearned, line.c_str());
}

struct Register {
    Register() { psx_mod_register_session_start(start); }
} s_register;
}  // namespace

void bof4_sound_delay(double now, bool calm) {
    static int seen = 0;
    const int delay = (int)(now + 0.5);
    if (!s_start || delay <= 0) return;
    if (!seen) seen = s_start;
    if (delay > seen) learn(seen = delay);
    else if (calm && delay == s_start) learn(delay - kStep);
}
