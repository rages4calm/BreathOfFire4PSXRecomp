#pragma once
#include <cstdint>

/* Sunlight and shadows on the maps, living grass and water (bof4_light.cpp). */
bool bof4_light_on();
bool bof4_ground_on();                                    /* grass and water with more in them (bof4_ground_shader.inc) */
bool bof4_wind_on();                                      /* the treetops sway (bof4_wind_shader.inc) */
inline bool bof4_light_needed() { return bof4_light_on() || bof4_ground_on() || bof4_wind_on(); }        /* the distances, the camera and the map */
bool bof4_open_air(uint32_t map, uint32_t section);       /* a place under the open sky, by day */
void bof4_light_map();                                    /* the game begins to draw the ground: its table of textures is at hand */
uint16_t bof4_light_far(double y, double foot_y, double foot_far);     /* how far away an upright picture is at this height of the screen */
void bof4_light_who(uint32_t record, double x, double y, double distance, double half_width);      /* an upright picture stands there: on the screen, how far away, how wide */
void bof4_light_shadow(uint32_t record);                   /* and has a round shadow, so it throws a real one too */
void bof4_light_list();                                   /* at every DrawOTag, before the list is sent */
