/* Text read aloud by a voice of the computer, and captions. Both off by default. */
#pragma once
#include <string>
#include <utility>
#include <vector>

struct CPUState;
void bof4_voice_script();                                /* before the game writes the next letters of a box */
void bof4_voice_line(CPUState *cpu);                     /* before it draws a whole line */
bool bof4_voice_talking();                               /* a page is being read aloud right now */
void bof4_voice_step();                                  /* every step of the game */
void bof4_voice_close();
std::vector<std::pair<std::string, std::string>> bof4_voices();   /* name in Windows, name for people */
std::vector<std::string> bof4_caption_lines(int columns);         /* what to show now, empty: nothing */
unsigned bof4_caption_number();                          /* changes with the caption */
bool bof4_caption_low();                                 /* at the bottom of the picture */
const char *bof4_button_name(int sign);                  /* the button shown for the game's circle, cross, triangle, square (bof4_buttons.cpp) */
