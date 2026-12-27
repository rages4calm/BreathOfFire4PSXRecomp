/* A save state of its own when the game closes, and back to it at the next start: see bof4_auto.cpp. */
#pragma once
#include <string>

void bof4_auto_step();                  /* from the vertical sync */
bool bof4_auto_ready();                 /* closing the game now makes an auto save */
bool bof4_auto_quit();                  /* the game is about to close. True: it saves first, and SDL_QUIT comes again by itself */
void bof4_auto_stop();                  /* no auto save and no auto load any more in this run */
void bof4_auto_restart();               /* the player wants the title screen, so the next start does not go back to the auto save */
bool bof4_auto_busy();                  /* the game has to run for a moment, whatever is open over it */
void bof4_auto_away(bool away);         /* a phone's app was left, or is in front again */
void bof4_auto_wait(int longest);       /* until that auto save is on the disk, at most so many milliseconds */
/* for the menu: by hand */
long long bof4_auto_when();             /* seconds since 1970; 0: no auto save, or not switched on */
std::string bof4_auto_refused();        /* why it does not load, in a player's words; empty when it does */
bool bof4_auto_load();
