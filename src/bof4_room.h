/* Where the room for people, effects and what we add to a picture ends: the map may have the last part of it (bof4_smooth.cpp). */
#pragma once
#include <cstdint>
uint32_t bof4_room_end(void);
/* This picture was begun before a saved state was loaded, or by it: what we know about its packets is about another picture. */
bool bof4_picture_loaded(void);
void bof4_exact(uint32_t at, double x, double y, double far);        /* where a corner is that we have written, parts of a dot included, and how far away (0: not said) */
void bof4_halves(uint32_t at, uint32_t packet);        /* cuts a piece in two that is too wide for the graphics chip */
void bof4_within_reach(uint32_t at, int margin);        /* ends a level piece sooner that reaches beyond what the chip knows */
void bof4_name(uint32_t first, uint32_t end, uint64_t name);         /* which thing this packet is, the same one in every picture: smooth motion follows it */
