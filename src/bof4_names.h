/* Names for our own pages. They are the game's own, read from its memory, so they follow a hack or a translation. The Japanese ones are
 * written in letters our pages do not have: there the American names stand in. */
#pragma once
#include "bof4_where.h"
#include "mod_plugins.h"

#include <cstdint>
#include <iterator>
#include <string>

inline std::string bof4_letters(uint32_t at, uint32_t most = 24) {
    std::string s;
    for (uint32_t i = 0; i < most; ++i) {
        const uint8_t c = psx_mod_read_byte(at + i);
        if (!c) break;
        if (c >= 32 && c < 127) s += (char)c;
    }
    return s;
}

#ifdef BOF4_JAPAN
namespace bof4_japan {
#include "japan_names.inc"
}
/* Items, weapons, armor, accessories, skills. "" while the game has not loaded its own list yet. */
inline std::string bof4_called(int kind, int number) {
    using namespace bof4_japan;
    constexpr uint32_t kNames = us(0x80021800);
    if ((kNames + psx_mod_read_word(kNames + 4 * (uint32_t)kind)) >> 24 != 0x80) return "";
    const auto of = [number](const auto &list) { return number >= 0 && number < (int)std::size(list) ? list[number] : ""; };
    return kind == 0 ? of(kThings0) : kind == 1 ? of(kThings1) : kind == 2 ? of(kThings2) : kind == 3 ? of(kThings3) : kind == 4 ? of(kThings4) : "";
}
inline std::string bof4_foe(int number) { return bof4_japan::kFoes[number & 255]; }
#else
inline std::string bof4_called(int kind, int number) {
    constexpr uint32_t kNames = us(0x80021800);
    const uint32_t list = kNames + psx_mod_read_word(kNames + 4 * (uint32_t)kind);
    return list >> 24 != 0x80 ? "" : bof4_letters(list + psx_mod_read_half(list + 2 * (uint32_t)number));
}
#endif
/* One of the seven people. */
inline std::string bof4_person(uint32_t who) {
    constexpr const char *kPeople[] = {"Ryu", "Nina", "Cray", "Scias", "Ursula", "Ershin", "Fou-Lu"};
    return kJapan ? kPeople[who % 7] : bof4_letters(us(0x8011A94C) + 0x98 * who);
}
