/* The mouse in the game itself (bof4_mouse.cpp). */
#pragma once
#include <cstdint>

uint16_t bof4_mouse_press();            /* once for every look at the first controller: what the mouse presses, in the game's own bit order */
bool bof4_mouse_click();                /* is its left button down? */
/* from the window, by way of bof4_menu.cpp */
void bof4_mouse_clicked();
void bof4_mouse_wheel(int steps);
void bof4_mouse_spent();                /* the settings menu closes: the press that did it is not one for the game */
