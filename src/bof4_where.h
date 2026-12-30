/* The addresses in this source are those of the American game. The Japanese one is the same program with everything a little further
 * along: us(...) says where a thing lies in the game this is built for, and code(...) what an instruction there reads. Both are looked
 * up while compiling, in src/japan_where.inc and src/japan_code.inc; one that is not in them does not compile. behind(...) is a place a
 * function comes back to, and that function: many programs of the game lie at the same address, and this says which one is meant. After
 * adding one, run tools/make_region_map.py. */
#pragma once
#include <cstdint>

enum : int { GAME_USA = 1, GAME_JAPAN = 2 };       /* Bof4Option::not_in */
#ifdef BOF4_JAPAN
inline constexpr int kGame = GAME_JAPAN;
#define BOF4_REGION "japan"             /* the folder of its saves */

namespace bof4_where {
struct Place { uint32_t american, here; };
struct Instruction { uint32_t at; int index; uint32_t here; };
inline constexpr Place kPlaces[] = {
#include "japan_where.inc"
};
inline constexpr Instruction kInstructions[] = {
#include "japan_code.inc"
};
}  // namespace bof4_where

consteval uint32_t us(uint32_t american) {
    for (const auto &p : bof4_where::kPlaces) if (p.american == american) return p.here;
    throw "not in the list of this game's addresses";
}
consteval uint32_t behind(uint32_t american, uint32_t) { return us(american | 1) & ~1u; }
consteval uint32_t code(uint32_t american, int index, uint32_t) {
    for (const auto &i : bof4_where::kInstructions) if (i.at == american && i.index == index) return i.here;
    throw "not in the list of this game's instructions";
}
#else
inline constexpr int kGame = GAME_USA;
#define BOF4_REGION ""
consteval uint32_t us(uint32_t american) { return american; }
consteval uint32_t behind(uint32_t american, uint32_t) { return american; }
consteval uint32_t code(uint32_t, int, uint32_t american) { return american; }
#endif
inline constexpr bool kJapan = kGame == GAME_JAPAN;
