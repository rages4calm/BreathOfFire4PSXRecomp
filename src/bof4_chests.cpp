/* Chests left to find. Every chest has a number, and the game keeps one bit for each that was opened. The list of a map's chests
 * is part of the map's data: records of people, helpers and chests, some of them only at a certain point of the story. The game
 * walks it in 801DFDE8 when a map is entered; this reads the same list without changing anything. */
#include "bof4_where.h"
#include "bof4_chests.h"

#include <bitset>
#include <cstdint>
#include <cstdio>
#include <iterator>

#include "bof4_options.h"
#include "host_osd.h"
#include "mod_plugins.h"

namespace {

constexpr uint32_t kOpened = us(0x8011B63C), kStory = us(0x8011B7D0), kMapData = us(0x80116BE8);
constexpr uint32_t kMode = us(0x80114850), kField = us(0x80114870), kBusy = us(0x801172AA), kMap = us(0x8011C944), kLevel = us(0x8011A956);
constexpr int kMapMode = 2, kWorld = 0x805, kNoNumber = 255, kDam = 0x400, kKeyBack = 9;

int byte(uint32_t at) { return psx_mod_read_byte(at); }
bool memory(uint32_t at) { return at >= 0x80010000 && at < 0x80200000; }

/* One question the list can ask, 801E1288. 0: no, 1: yes, 2: it depends on the room or on something else that changes. */
int answer(int kind, uint32_t at, int section) {
    switch (kind) {
    case 7: return section < 0 ? 2 : section == byte(at);
    case 0: return byte(us(0x8011B7C0)) == byte(at);
    case 3: return byte(us(0x8011B7A5)) == byte(at);
    case 4: return byte(us(0x8011B7B5)) == byte(at);
    case 14: return psx_mod_read_word(kStory + 4u * (uint32_t)byte(at)) >> (byte(at + 1) & 31) & 1;
    default: return 2;
    }
}
int length(int kind) { return kind == 6 || kind == 14 ? 2 : kind == 12 ? 0 : 1; }
int no(int a) { return a == 2 ? 2 : !a; }
int either(int a, int b) { return a == 1 || b == 1 ? 1 : a == 2 || b == 2 ? 2 : 0; }

/* The numbers of the chests on this map that can be there now. `gone`: those of them that stand there only until something happens in
 * the story, and on no other map later. With a section only those of that part, and in `places` where they stand. */
std::bitset<256> here(std::bitset<256> *gone = nullptr, int section = -1, std::vector<Bof4Chest> *places = nullptr) {
    constexpr uint8_t kRecord[] = {13, 13, 13, 13, 13, 13, 13, 12, 7, 10, 20, 20, 20, 3, 2, 2, 2, 2, 2, 2, 13, 13};
    constexpr int kChest = 9, kDeep = 16;
    std::bitset<256> found;
    const uint32_t data = psx_mod_read_word(kMapData);
    uint32_t at = memory(data) ? psx_mod_read_word(data + 16) : 0;
    struct { bool outside, now, done; int said, asks; bool until, unless; } level[kDeep] = {{true, true, false, 1, 0, false, false}};       /* until: what is inside goes with a bit of the story; unless: what follows "otherwise" does */
    int deep = 0;
    for (int i = 0; i < 2000 && memory(at); ++i) {
        const int c = byte(at);
        if (c == 0xFF) break;
        if (c < 0xF0) {
            if (c >= (int)std::size(kRecord)) return {};
            if (c == kChest && level[deep].now && byte(at + 1) != kNoNumber) {
                found.set((size_t)byte(at + 1));
                if (places) places->push_back({byte(at + 1), byte(at + 2), byte(at + 3), byte(at + 4)});
                bool goes = false;
                for (int k = 1; k <= deep; ++k) goes |= level[k].until;
                if (gone && goes) gone->set((size_t)byte(at + 1));
            }
            at += kRecord[c];
            continue;
        }
        ++at;
        const bool now = level[deep].now;
        switch (c) {
        case 0xF0: case 0xF1: case 0xF2: case 0xF3: case 0xF4: case 0xF5: {
            const int first = byte(at++), a = answer(first, at, section);
            at += (uint32_t)length(first);
            int b = 0;
            if (c != 0xF0 && c != 0xF3) { const int second = byte(at++); b = answer(second, at, section); at += (uint32_t)length(second); }
            const int said = c == 0xF0 ? a : c == 0xF1 ? either(a, b) : c == 0xF2 ? either(a, no(b)) : c == 0xF3 ? no(a) : c == 0xF4 ? either(no(a), no(b)) : either(no(a), b);
            if (++deep >= kDeep) return {};
            level[deep] = {now, now && said, false, said, 0, c == 0xF3 && first == 14, c == 0xF0 && first == 14};
            break;
        }
        case 0xF8: { const int asks = byte(at++); if (++deep >= kDeep) return {}; level[deep] = {now, false, false, 0, asks, false, false}; break; }
        case 0xF9: { const int said = answer(level[deep].asks, at, section); at += (uint32_t)length(level[deep].asks);
                     level[deep].now = level[deep].outside && said && !level[deep].done; level[deep].done |= said == 1; break; }
        case 0xFA: level[deep].now = level[deep].outside && !level[deep].done; break;
        case 0xFB: level[deep].now = false; break;
        case 0xFC: level[deep].now = level[deep].outside && level[deep].said != 1; level[deep].until = level[deep].unless; break;
        case 0xFD: case 0xFE: if (deep) --deep; break;
        default: break;
        }
    }
    return found;
}

/* How many are left, and in `soon` how many of them only now: the Dam closes once its key is given back, and a few chests are
 * taken away by the story. */
int left_here(int *soon = nullptr) {
    std::bitset<256> gone;
    const std::bitset<256> all = here(&gone);
    if (psx_mod_read_half(kMap) == kDam && (psx_mod_read_word(kStory + 4) >> kKeyBack & 1) == 0) gone = all;
    int n = 0;
    if (soon) *soon = 0;
    for (int i = 0; soon && i < 256; ++i) *soon += gone[(size_t)i] && !bof4_chest_opened(i);
    for (int i = 0; i < 256; ++i) n += all[(size_t)i] && !bof4_chest_opened(i);
    return n;
}

int s_told = -1, s_quiet = 0, s_say = 0;
unsigned s_seen = 0;

/* For tests: the chests of this map, and which of them are open. */
int command(const char *, char *out, int cap) {
    const std::bitset<256> all = here();
    int soon = 0, n = left_here(&soon);
    n = std::snprintf(out, (size_t)cap, "%d left, %d only now:", n, soon);
    for (int i = 0; i < 256 && n < cap - 8; ++i) if (all[(size_t)i]) n += std::snprintf(out + n, (size_t)(cap - n), " %d%s", i, bof4_chest_opened(i) ? "+" : "");
    return 0;
}
struct Register {
    Register() { psx_mod_register_command("bof4.chests", command); }
} s_register;

}  // namespace

std::vector<Bof4Chest> bof4_chests_of(int section) {
    std::vector<Bof4Chest> places;
    if (here(nullptr, section, &places).none()) places.clear();
    return places;
}
bool bof4_chest_opened(int number) { return byte(kOpened + (uint32_t)number / 8) >> (number & 7) & 1; }

void bof4_chests_step() {
    if (s_seen != bof4_options_generation) { s_seen = bof4_options_generation; s_say = bof4_option_index("comfort.treasure"); s_told = -1; }
    if (!s_say) return;
    const int map = psx_mod_read_half(kMap), level = byte(kLevel);
    const bool walks = psx_mod_read_half(kMode) == kMapMode && !byte(kField) && !(byte(kBusy) & 0x40) && map != kWorld && level > 0 && level < 100;
    if (!walks) { s_quiet = 0; return; }
    if (map == s_told || ++s_quiet < 40) return;             /* once on every map, when the party has walked freely for a moment */
    s_told = map;
    int soon = 0;
    if (const int n = left_here(&soon); s_say == 1 ? soon : n) {
        char text[120];
        const char *const go = !soon ? "" : n == 1 ? " Later in the story it is gone for good." : soon == n ? " Later in the story they are gone for good." : " Some are gone for good later in the story.";
        std::snprintf(text, sizeof text, "%d chest%s left here.%s", n, n == 1 ? "" : "s", go);
        host_osd_push(text, soon ? 7000 : 3000);
    }
}
