/* The keys for marking a bug while playing (bof4_playtest.cpp). Off unless diagnostics/on.txt is in the game's folder. */
#pragma once
#include <string>

bool bof4_playtest_on();
void bof4_playtest_step();                             /* every step of the game */
bool bof4_playtest_key(int key, const char *over);     /* 'b', 'n' or ','; `over`: the page of the menu that is open, or nullptr */
/* With OpenGL ready, before anything of ours is drawn (the clip), and after it (the picture of a mark). */
void bof4_playtest_before_menu(int w, int h);
void bof4_playtest_after_menu(int w, int h);
std::string bof4_playtest_banner();                    /* "MARK 3" for a moment after a mark */
void bof4_playtest_detach();                           /* the OpenGL context goes away */
