/* Files that a translation made longer.
 *
 * Longer texts make a map's file longer, and then it has no room between its neighbours on the disc. The Companion packs such files
 * whole into longer.bin, beside the rest of the translation (launcher/DiscChanges.cs). The toolkit puts them behind the end of the
 * disc, where the drive reads them like any other. The game asks for a file by its number and finds the place in a list in its
 * program; how long it is stands in the file itself. So the list gets the new places, before the game loads its first file, and
 * again after a saved state that was made with another copy of the disc: what lies behind the end depends on where that is. */
#include "bof4_files.h"
#include "cpu_state.h"
#include "mod_plugins.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

struct Longer { uint32_t entry, sector; };
std::vector<Longer> s_longer;

void leave() { s_longer.clear(); }

/* "BOF4LONG", how many files, how many sectors; for each file where its place stands and which of the sectors is its first; the sectors. */
void mount() {
    const uint8_t *all = nullptr;
    uint64_t size = 0;
    uint32_t files = 0, sectors = 0, first = 0;
    leave();
    const auto word = [&](uint64_t at) { uint32_t v; std::memcpy(&v, all + at, 4); return v; };
    if (psx_mod_current_resource_bytes("longer", &all, &size) && size > 16 && !std::memcmp(all, "BOF4LONG", 8)) files = word(8), sectors = word(12);
    const uint64_t head = 16 + 8ull * files;
    if (!files || size != head + 2336ull * sectors || !psx_mod_append_disc_extent("longer", head, sectors, &first)) {
        std::fprintf(stderr, "[bof4] the translation's longer files cannot be put behind the disc\n");
        return;
    }
    for (uint32_t i = 0; i < files; i++) s_longer.push_back({word(16 + 8ull * i), first + word(20 + 8ull * i)});
    std::fprintf(stderr, "[bof4] %u longer files of the translation, from sector %u on\n", files, first);
}

struct Register {
    Register() {
        psx_mod_register_activation_plugin("bof4.longer", mount);
        psx_mod_register_session_reset_plugin("bof4.longer", leave);
    }
} s_register;

}  // namespace

void bof4_files_place(void) {
    for (const Longer &file : s_longer)
        if (psx_mod_read_word(file.entry) != file.sector) psx_mod_write_word(file.entry, file.sector);
}
