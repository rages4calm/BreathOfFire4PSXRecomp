/* Proves that a game begun before the server ever answered is still there afterwards: python tools/test/ap/offline_check.py
 * builds and runs this. The game's side of Archipelago is the real one; the server's answers and the console's memory are
 * made up here. */
#include "../../../src/bof4_ap.h"
#include "../../../src/bof4_ap_net.h"
#include "../../../src/bof4_options.h"
#include "../../../src/bof4_rando.h"
#include "cpu_state.h"
#include "func_override.h"
#include "host_osd.h"
#include "mod_plugins.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>

static std::string s_folder, s_slot, s_room;
static int s_state;

extern "C" {
const char *bof4_folder(void) { return s_folder.c_str(); }
const Bof4Option *bof4_option_find(const char *) { return nullptr; }
int bof4_hack_blocks(const Bof4Option *) { return 0; }
int bof4_option_index(const char *) { return 0; }
int bof4_option_set(const char *, const char *) { return 1; }
int func_override_add_guarded(const char *, uint32_t, FuncOverrideFn, const uint32_t *, int, int32_t) { return 0; }
void func_override_call_original(CPUState *) {}
void host_osd_push(const char *, int) {}
static std::map<uint32_t, uint8_t> s_memory;
uint8_t psx_mod_read_byte(uint32_t a) { const auto it = s_memory.find(a); return it == s_memory.end() ? 0 : it->second; }
void psx_mod_write_byte(uint32_t a, uint8_t v) { s_memory[a] = v; }
uint16_t psx_mod_read_half(uint32_t a) { return (uint16_t)(psx_mod_read_byte(a) | psx_mod_read_byte(a + 1) << 8); }
uint32_t psx_mod_read_word(uint32_t a) { return psx_mod_read_half(a) | (uint32_t)psx_mod_read_half(a + 2) << 16; }
void psx_mod_write_half(uint32_t a, uint16_t v) { for (uint32_t i = 0; i < 2; ++i) s_memory[a + i] = (uint8_t)(v >> 8 * i); }
void psx_mod_write_word(uint32_t a, uint32_t v) { for (uint32_t i = 0; i < 4; ++i) s_memory[a + i] = (uint8_t)(v >> 8 * i); }
uint32_t psx_mod_call_guest(CPUState *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) { return 0; }

void Bof4ApNetStart(const Bof4ApNetConfig *) {}
void Bof4ApNetStop(void) {}
int Bof4ApNetStatus(char *text, size_t cap) { if (text && cap) text[0] = 0; return s_state; }
int Bof4ApNetWaitRoom(int, char *seed, size_t cap) { if (s_room.empty()) return 0; std::snprintf(seed, cap, "%s", s_room.c_str()); return 1; }
int Bof4ApNetSlot(void) { return 1; }
int Bof4ApNetReceivedCount(void) { return 0; }
int Bof4ApNetReceived(int, Bof4ApNetItem *) { return 0; }
int Bof4ApNetScout(int64_t, Bof4ApNetItem *) { return 0; }
int Bof4ApNetItemName(int64_t, int, char *, size_t) { return 0; }
int Bof4ApNetLocationName(int64_t, int, char *, size_t) { return 0; }
int Bof4ApNetTakeHint(Bof4ApNetHint *) { return 0; }
int Bof4ApNetPlayerName(int, char *, size_t) { return 0; }
int Bof4ApNetPlayerGameIs(int, const char *) { return 0; }
void Bof4ApNetCheckLocations(const int64_t *, int) {}
void Bof4ApNetGoal(void) {}
void Bof4ApNetSetScoutList(const int64_t *, int) {}
int Bof4ApNetLocationInRoom(int64_t) { return -1; }
int Bof4ApNetSlotDeathLink(void) { return -1; }
void Bof4ApNetSetDeathLink(int) {}
int Bof4ApNetDeathLink(void) { return 0; }
void Bof4ApNetSendDeath(const char *) {}
int Bof4ApNetTakeDeath(char *, size_t, char *, size_t) { return 0; }
}
std::string bof4_ini_row(const char *id) { return !std::strcmp(id, "archipelago.enabled") ? "true" : !std::strcmp(id, "archipelago.slot") ? s_slot : ""; }
std::string bof4_rando_name(const Bof4Thing &) { return "?"; }
const char *bof4_guide_gene(int) { return "?"; }

/* One start of the game: program FOLDER SLOT ROOM-AT-THE-START ROOM-LATER ("-": no answer). Prints the folder for the saves. */
int main(int, char **argv) {
    const auto answer = [](const char *text) { return std::string(std::strcmp(text, "-") ? text : ""); };
    s_folder = std::string(argv[1]) + "/";
    s_slot = argv[2];
    s_room = answer(argv[3]);
    const std::string saves = bof4_ap_start();
    std::filesystem::create_directories(std::filesystem::u8path(s_folder + "saves/" + saves));      /* as bof4_rando_start() does */
    s_state = s_room.empty() ? kBof4ApNet_Connecting : kBof4ApNet_Connected;
    bof4_ap_step();
    if (s_room.empty() && !(s_room = answer(argv[4])).empty()) { s_state = kBof4ApNet_Connected; bof4_ap_step(); }
    std::printf("%s\n", saves.c_str());
    return 0;
}
