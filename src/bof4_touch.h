/* Buttons on a touch screen: see bof4_touch.cpp. */
#pragma once
#include <cstdint>

uint16_t bof4_touch_pad();              /* once for every look at the first controller: what is pressed on the screen, in the game's own bit order */
int bof4_touch_below();                 /* the phone is upright: the buttons are under the picture, not on it */
void bof4_speed_step();                 /* bof4_speed.cpp: how fast the game runs, for the log */
void bof4_sound_delay(double now, bool calm);           /* bof4_sound.cpp: what the sound's delay is; calm: ten minutes without a gap */
/* bof4_menu.cpp */
int bof4_menu_is_open();
int bof4_menu_on_saves();               /* its page of save states, with no question in front */
int bof4_menu_is_ready();
const char *bof4_menu_missing();        /* why it did not start, or "" */
