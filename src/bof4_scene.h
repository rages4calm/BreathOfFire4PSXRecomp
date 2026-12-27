/* Pieces of a map as the game has them: the ground, the walls and the models of one place, with their pictures, and a drawing of
 * them from above, turned the way somebody looks. Used by the map of the Guide.
 *
 * Places here are in 64ths of a cell the party walks over, the third one up. */
#pragma once
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

struct Bof4Texture { uint8_t w = 0, h = 0; std::vector<uint16_t> px; };       /* 0: nothing there; bit 15: may be seen through */
struct Bof4Piece {                      /* four corners in the order of the console: across, then down */
    int16_t at[4][3];
    uint16_t light[4];                  /* the colour of each corner, five bits each, red on top; 16 leaves the picture as it is */
    uint16_t texture;
    uint8_t x, z;                       /* the cell its middle lies on */
    uint8_t floor, look;                /* look: bit 0 see-through, bits 1 and 2 how, bit 3 far back, bit 4 ground */
    uint8_t away, spare;                /* the sides it is not shown from, a bit each */
};
static_assert(sizeof(Bof4Piece) == 40, "written to a file as it is");
struct Bof4Scene {
    std::vector<Bof4Piece> pieces;
    std::vector<Bof4Texture> textures;
    std::map<std::pair<uint64_t, uint32_t>, uint16_t> known;        /* a picture's place in video memory -> its number */
    int height(double x, double z, int floor) const;    /* of the ground there; floor -1: the lowest one that has ground */
};
struct Bof4Picture {
    int w = 0, h = 0, left = 0, top = 0;
    double scale = 1, side = 1, front = 0, down = 1, rise = 0;      /* dots for each 64th; the way it is turned, as cosine and sine; how steep */
    std::vector<uint32_t> px;                           /* 0 where nothing is */
    void place(double x, double z, double up, int *to_x, int *to_y) const;    /* where a point of the map lies in it */
};
void bof4_scene_take(Bof4Scene &scene); /* the place that is loaded, all of it */
/* What of it is in the game's own picture now, in the old shape of 4:3: calls back for every piece. */
struct Bof4Look { double m[3][3], move[3], at[3], width; bool good; };
Bof4Look bof4_scene_look();             /* the game's camera */
bool bof4_scene_sees(const Bof4Look &look, const Bof4Piece &piece);
int bof4_scene_turn(const Bof4Look &look);              /* which way it looks, 0 to 4095 */
Bof4Picture bof4_scene_draw(const Bof4Scene &scene, int turn, bool flat);
