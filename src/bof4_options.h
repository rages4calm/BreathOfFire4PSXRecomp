/* The options of options/options.json, and bof4.ini, where the game keeps its own ones. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

typedef struct Bof4Option {
    const char *id, *label, *help;
    int page;                       /* index in bof4_page_* */
    int own;                        /* 1: kept in bof4.ini, 0: the toolkit's settings.toml */
    int bare;                       /* written without quotes in settings.toml */
    const char *def;
    const char *const *values, *const *labels;
    int count;                      /* 0: free text */
    const char *when, *when_values; /* only of use while option `when` has one of these values ("a|b") */
    int stick;                      /* 1: the stick's dead zone, 0 to 32767: chosen in percent, and other values are the player's own */
    const char *folder;             /* its choices are also the folders in this one, beside the game: packs */
    int voices;                     /* 1: its choices are also the voices of the computer */
    int clash;                      /* stays at its default while playing: 1 a hack, 2 any hack or translation, 3 a translation */
    int desktop;                    /* 1: of no use on a phone, and not shown there; -1: only of use there */
    int not_in;                     /* the games (bof4_where.h, GAME_...) that do not have it: a switch is off there, anything else stays at its default */
} Bof4Option;

int bof4_option_count(void);
const Bof4Option *bof4_option(int index);
const Bof4Option *bof4_option_find(const char *id);
/* The hack or translation the launcher switched on (mods/state.toml), or "" for the original game. */
const char *bof4_hack_name(void);
int bof4_hack_blocks(const Bof4Option *option);
const char *bof4_option_blocked(const Bof4Option *option);      /* its value while it is blocked */
int bof4_page_count(void);
const char *bof4_page_label(int page);
const char *bof4_page_about(int page);

/* The game's own options (own == 1). The value is the text in bof4.ini, or the default. */
const char *bof4_option_get(const char *id);
int bof4_option_set(const char *id, const char *value);  /* 1 = saved; 2 = only until the game ends, bof4.ini cannot be written; 0 = not a value of this option */
/* The place of the value in the option's list of choices: 0 is off for a bool. An option the hack of today clashes with is at its default. For the game's code, which
 * asks every frame: `generation` changes whenever any value does. */
int bof4_option_index(const char *id);
/* A line of bof4.ini that is no option and has no row anywhere: the pressed shortcuts (bof4_press.h). "" when it is not there; setting it to "" takes it out. */
const char *bof4_note_get(const char *id);
int bof4_note_set(const char *id, const char *value);    /* as bof4_option_set */

extern volatile unsigned bof4_options_generation;

/* Called every step of the game (bof4_step.cpp). */
void bof4_screen_step(void);
void bof4_loading_step(void);
int bof4_loading_blanks(void);                         /* a map is loading fast: how many blanks of the screen the game waits for, or -1 */
void bof4_pictures_step(void);                         /* which picture pack is on */
void bof4_picture_step(void);
void bof4_menu_step(void);
void bof4_edges_list(unsigned int list);                   /* then the slanted edges of its tiles, so that no dark dots show there */
void bof4_picture_send(unsigned int list);                 /* the picture is made: its painted backdrop is widened before it is drawn */
void bof4_spells_send(unsigned int list, int place);       /* and what great spells show instead of the place */
int bof4_moon(unsigned int at);              /* one piece of them, already right as it is */
void bof4_buttons_step(struct CPUState *cpu);
void bof4_camera_step(void);
void bof4_uncut_step(void);
void bof4_store_step(void);
void bof4_store_arrive(struct CPUState *cpu);         /* a map was loaded, before its people do anything */

void bof4_guide_wait(void);                            /* says what to do next after a game was loaded */
void bof4_guide_step(void);                            /* says when a master has something new to teach */
void bof4_minigames_step(void);                        /* says how a small game works */
unsigned short bof4_minigames_press(struct CPUState *cpu);   /* what a small game that plays itself wants pressed, or 0 */
void bof4_cheats_step(void);                           /* health and AP that stay full */
int bof4_comfort_wait(struct CPUState *cpu);           /* the game waits for the next blank of the screen: 1 = it need not */

/* Started with the disc of another country: starts the program made for it, and does not come back. */
void bof4_other_disc(void);
/* The folder of the player's files, with a slash at the end. */
const char *bof4_folder(void);
/* Whether this word is on the command line. */
int bof4_started_with(const char *word);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
#include <cstdint>
#include <vector>
struct Bof4Sky { uint32_t at, page; };                     /* a packet, sprite or square, and the page its picture is on */
const std::vector<std::vector<Bof4Sky>> &bof4_picture_sky(void);     /* the pieces of the sky in the picture that was just made, then those of fog or snow in front */
#endif
