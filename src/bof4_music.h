/* Music packs: see bof4_music.cpp. Songs are numbered from 1, in the order of bof4_songs.inc. */
#pragma once
void bof4_music_step(void);
int bof4_song_count(void);
const char *bof4_song_name(int song);
int bof4_song_track(int song);           /* the game's own number for it */
bool bof4_song_with_fights(int song);    /* its music file also holds a fight and its end */
int bof4_song_now(void);                 /* the one the game is playing, 0: none */
bool bof4_song_in_memory(int song);
bool bof4_song_in_pack(int song);

/* The jukebox: see bof4_jukebox.cpp. */
struct CPUState;
bool bof4_jukebox_ready(void);
int bof4_jukebox_song(void);             /* the chosen one, 0: none */
void bof4_jukebox_play(int song);        /* 0: back to the music of the place */
void bof4_jukebox_step(CPUState *cpu);
void bof4_jukebox_load(unsigned file);
bool bof4_jukebox_waits(void);           /* a song is being loaded for the player: no buttons until it is there */
