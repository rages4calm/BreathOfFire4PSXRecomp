/* The jukebox: plays any song of the game while the party walks around. The game does the work itself, with the calls its
 * own scenes make. A chosen song goes on in the next places too, until it is stopped here; a scene that asks for a song of
 * its own still gets it, and so do the small games that change songs while they run. The randomizer's songs of places come in
 * here too: they stand in for the place's own in the same way.
 *
 * What is chosen is kept in the game's memory, so saved states and rewinding stay right. */
#include "bof4_where.h"
#include "bof4_music.h"
#include "bof4_rando.h"

#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace {
constexpr uint32_t kGameMode = us(0x80114850), kWanted = us(0x80116BCE), kFile = us(0x80116BD0), kNow = us(0x80116BDC);    /* two songs each: the second lies over the first */
constexpr uint32_t kTracks = us(0x801A0E7C), kLoader = us(0x8011C99E);          /* (music file, song in it) by track; 4: nothing is being loaded */
constexpr uint32_t kPlaceMusic = us(0x801CFE5C), kRequest = us(0x80190FA4), kStart = us(0x80191018), kStop = us(0x801910C4), kPause = us(0x80191134);
constexpr uint32_t kStartId = us(0x8013E320), kStopId = us(0x8013E54C), kLoop = behind(0x801396D8, 0x801617B4);
constexpr int kTrackCount = 129, kNone = 0xFF;

/* Ours, in memory the game keeps nothing in, behind what bof4_buttons.cpp needs. */
constexpr uint32_t kOurs = us(0x8001D7E0), kMark = 0x314B554A;
enum Kept : uint32_t { SONG = 4, PLACE, PLACE2, STATE, NEXT, NEXT2 };
enum State { IDLE, ASKED, LOADING };

bool s_own = false;                                        /* the call comes from here */

int kept(Kept what) { return psx_mod_read_word(kOurs) == kMark ? psx_mod_read_byte(kOurs + what) : what >= PLACE && what != STATE ? kNone : 0; }
void keep(Kept what, int value) {
    if (psx_mod_read_word(kOurs) != kMark) {
        for (const Kept k : {SONG, STATE}) psx_mod_write_byte(kOurs + k, 0);
        for (const Kept k : {PLACE, PLACE2, NEXT, NEXT2}) psx_mod_write_byte(kOurs + k, kNone);
        psx_mod_write_word(kOurs, kMark);
    }
    psx_mod_write_byte(kOurs + what, (uint8_t)value);
}
int file_of(int track) { return track < kTrackCount ? psx_mod_read_half(kTracks + 4 * (uint32_t)track) : 0; }

/* Fishing, the faeries' practice and the sandflier race: their music follows the play, and all of it is in one file. */
bool small_game(int track) {
    const int file = file_of(track) - 0x10;
    for (const int own : {9, 10, 38, 58, 59, 60}) if (file == own) return true;
    return false;
}

void ask_for(int first, int second) { keep(NEXT, first); keep(NEXT2, second); keep(STATE, ASKED); }

/* The game looks up the songs of a place: for the door the party goes through, on arrival, and after a scene. */
int place_music(CPUState *cpu) {
    func_override_call_original(cpu);
    if (const int own = psx_mod_read_byte(kWanted), other = bof4_rando_track(own); other != own) psx_mod_write_byte(kWanted, (uint8_t)other);
    const int first = psx_mod_read_byte(kWanted), second = psx_mod_read_byte(kWanted + 1), song = kept(SONG);
    if (!song) return 1;
    keep(PLACE, first);
    keep(PLACE2, second);
    if ((first == kNone && second == kNone) || small_game(first)) return 1;     /* a quiet place stays quiet */
    psx_mod_write_byte(kWanted, (uint8_t)bof4_song_track(song));
    psx_mod_write_byte(kWanted + 1, kNone);
    return 1;
}

/* With the randomizer the place's own song is another one. A scene that means it means the other one. */
bool stands_in(int track) { return bof4_rando_track(track) != track && file_of(bof4_rando_track(track)) == psx_mod_read_half(kFile); }

/* A scene starts a song of the file that belongs to the place, but the chosen song's file is there instead. */
int start(CPUState *cpu) {
    const int track = cpu->gpr[4] & 0xFF;
    if (s_own || track >= kTrackCount || (!kept(SONG) && !bof4_rando_music())) return 0;
    const bool busy = kept(STATE) != IDLE;
    if (!busy && file_of(track) == psx_mod_read_half(kFile)) return 0;
    if (!busy && !kept(SONG) && stands_in(track)) { cpu->gpr[4] = (uint32_t)bof4_rando_track(track); return 0; }
    if (busy && kept(NEXT) != track && kept(NEXT) != kNone && file_of(kept(NEXT)) == file_of(track)) keep(NEXT2, track);
    else if (kept(NEXT) != track || !busy) ask_for(track, kNone);
    return 1;
}

/* The same for a scene that stops it. */
int stop(CPUState *cpu) {
    const int track = cpu->gpr[4] & 0xFF;
    if (!s_own && !kept(SONG) && track < kTrackCount && psx_mod_read_byte(kNow) != track && psx_mod_read_byte(kNow + 2) != track && stands_in(track)) cpu->gpr[4] = (uint32_t)bof4_rando_track(track);
    return 0;
}

/* Most songs come with a fight in the same file. The others go on through it. */
bool through_the_fight(void) {
    const int song = kept(SONG);
    return song && !bof4_song_with_fights(song) && psx_mod_read_byte(kNow) == bof4_song_track(song);
}
int pause(CPUState *cpu) {
    const uint32_t from = cpu->gpr[31];
    return (from == behind(0x80190914, 0x80191134) || from == behind(0x8019092C, 0x80191134)) && through_the_fight();
}
int start_id(CPUState *cpu) {
    const uint32_t from = cpu->gpr[31];
    if (from != behind(0x80190934, 0x8013E320) && from != behind(0x801D2420, 0x8013E320)) return 0;            /* the fight begins; it is won */
    if (!through_the_fight() && !(kept(SONG) && !psx_mod_read_half(kFile))) return 0;      /* no file: a scene's fight came while it was loading */
    cpu->gpr[2] = (uint32_t)-1;
    return 1;
}
int stop_id(CPUState *cpu) {
    if ((cpu->gpr[4] & 0xFFFE) != 0x100) return 0;
    for (const uint32_t from : {behind(0x801D2418, 0x8013E54C), behind(0x801AB79C, 0x8013E54C), behind(0x801AB7A4, 0x8013E54C), behind(0x801ABA4C, 0x8013E54C), behind(0x801AC330, 0x8013E54C)}) if (cpu->gpr[31] == from) return through_the_fight();
    return 0;
}

#if !defined(PSX_NO_DEBUG_TOOLS)
int command(const char *args, char *reply, int cap) {
    if (args && *args) bof4_jukebox_play(std::atoi(args));
    std::snprintf(reply, (size_t)cap, "song %d place %d %d state %d next %d %d now %d %d wanted %d %d file %d", kept(SONG), kept(PLACE), kept(PLACE2), kept(STATE), kept(NEXT), kept(NEXT2),
                  psx_mod_read_byte(kNow), psx_mod_read_byte(kNow + 2), psx_mod_read_byte(kWanted), psx_mod_read_byte(kWanted + 1), psx_mod_read_half(kFile) - 0x10);
    return 0;
}
#endif
struct Register {
    Register() {
        func_override_add("bof4.jukebox.place", kPlaceMusic, place_music, FO_CREDIT_SELF);
        func_override_add("bof4.jukebox.start", kStart, start, FO_CREDIT_SELF);
        func_override_add("bof4.jukebox.stop", kStop, stop, FO_CREDIT_SELF);
        func_override_add("bof4.jukebox.pause", kPause, pause, FO_CREDIT_SELF);
        func_override_add("bof4.jukebox.start_id", kStartId, start_id, FO_CREDIT_SELF);
        func_override_add("bof4.jukebox.stop_id", kStopId, stop_id, FO_CREDIT_SELF);
#if !defined(PSX_NO_DEBUG_TOOLS)
        psx_mod_register_command("bof4.jukebox", command);
#endif
    }
} s_register;
}  // namespace

int bof4_jukebox_song(void) { return kept(SONG); }
bool bof4_jukebox_ready(void) { return psx_mod_read_byte(kGameMode) == 2; }
bool bof4_jukebox_waits(void) { return kept(STATE) == LOADING; }

void bof4_jukebox_play(int song) {
    const int was = kept(SONG);
    if (song < 0 || song > bof4_song_count() || (!song && !was)) return;
    if (!was) { keep(PLACE, psx_mod_read_byte(kWanted)); keep(PLACE2, psx_mod_read_byte(kWanted + 1)); }
    keep(SONG, song);
    if (song) ask_for(bof4_song_track(song), kNone);
    else ask_for(kept(PLACE), kept(PLACE2));
    psx_mod_write_byte(kWanted, (uint8_t)kept(NEXT));
    psx_mod_write_byte(kWanted + 1, (uint8_t)kept(NEXT2));
}

/* The game starts to load a file (bof4_loading.cpp). While our song is on its way, anything else comes first, and another song
 * takes the place of ours. */
void bof4_jukebox_load(unsigned file) {
    if (s_own || kept(STATE) != LOADING || file == psx_mod_read_half(kFile)) return;      /* ours, from its beginning once more */
    if (file >= 0x10 && file < 0x5C) keep(STATE, IDLE);
    else { psx_mod_write_half(kFile, 0); keep(STATE, ASKED); }
}

/* Once per step of the game. */
void bof4_jukebox_step(CPUState *cpu) {
    const int state = kept(STATE), mode = psx_mod_read_byte(kGameMode);
    if (state == IDLE || psx_mod_read_byte(kLoader) != 4 || (state == ASKED && mode != 2 && mode != 4)) return;      /* walking, talking */
    const auto call = [cpu](uint32_t function, int track) {
        s_own = true;
        const uint32_t result = psx_mod_call_guest(cpu, function, kLoop, (uint32_t)track, 0, 0, 0);
        s_own = false;
        return result & 0xFF;
    };
    const int next[] = {kept(NEXT), kept(NEXT2)};
    if (state == ASKED) {
        for (const uint32_t slot : {0u, 2u})
            if (const int now = psx_mod_read_byte(kNow + slot); now != kNone && now != next[0] && now != next[1]) call(kStop, now);
        const int one = next[0] != kNone ? next[0] : next[1];
        if (one != kNone && call(kRequest, one)) { keep(STATE, LOADING); return; }
    }
    for (const int track : next) if (track != kNone) call(kStart, track);
    keep(STATE, IDLE);
}
