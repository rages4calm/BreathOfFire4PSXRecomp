/* The map of the Guide: what the party has seen of a place, with its chests and ways out. */
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

struct Bof4Found { int all = 0, had = 0; };
struct Bof4MapText { std::string name; Bof4Found chests, spots; int part = 1, parts = 1; bool world = false, here = false, empty = true, soon = false; };       /* soon: once the party walks here */

/* A place is a number: the game's map, and which part of it. */
constexpr int bof4_map_place(int map, int part) { return map << 8 | part; }

bool bof4_map_on();
void bof4_map_step();                   /* from the vertical sync */
void bof4_map_close();                  /* write what is new */
void bof4_map_choose(int place);        /* the place to show; -1: where the party is */
int bof4_map_chosen();
void bof4_map_other(int by);            /* another part of the same place that the party has been to */
std::vector<std::pair<std::string, int>> bof4_map_places();      /* everywhere the party has been: the name, and one part of it */
int bof4_map_first(int place);          /* the part of it that stands in that list */
Bof4MapText bof4_map_text();
/* The chosen place as a picture of w by h dots; the marks are `size` times as large as they are drawn. The pans are kept
 * inside what there is to see. */
void bof4_map_draw(std::vector<uint32_t> &px, int w, int h, int size, bool close, int *pan_x, int *pan_y);
void bof4_map_aim(int x, int y);        /* a point of that picture to look at closer next */
